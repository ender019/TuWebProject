#include "server/server.hpp"

#include <arpa/inet.h>
#include <cerrno>
#include <cstring>
#include <functional>
#include <memory>
#include <netinet/in.h>
#include <pthread.h>
#include <signal.h>
#include <string>
#include <sys/epoll.h>
#include <sys/signalfd.h>
#include <sys/socket.h>
#include <unistd.h>

#include <string_view>

#include "core/conn_manager.hpp"
#include "utils/cli_logger.hpp"

namespace TuWeb {

    ////////////////////////////////////////////////////////////////////
    // ------------------------- Server ----------------------------- //
    ////////////////////////////////////////////////////////////////////

    // -------------------- Приватные методы сервера --------------------

    int Server::process(Core::Connection *conn) const noexcept {
        const int parse_status = _parser.parse(conn);
        if (parse_status == -1) {
            std::string error = "Invalid HTTP request";
            _logger->warn("Incorrect request: {}", error);
            _parser.error(conn, std::move(error));
            return -1;
        } else if (parse_status == 0) {
            return 0;
        }
        _logger->debug("Process socket {}", conn->get_fd());

        conn->set_status(Core::Connection::Status::PROCESS);
        _logger->trace("[request] fd{}\n{}", conn->get_fd(), conn->get_input());
        auto ctx = _parser.get_context(conn);
        if (!ctx) {
            _parser.error(conn, "");
            _logger->warn("Incorrect request: can`t get context");
            return -1;
        }
        if (!ctx->has_error()) {
//            _logger->info("handle {}", context.get_path());
            _router.handle(*ctx);
        }

        _logger->debug("handled {}", ctx->get_path());
        _parser.build(conn, *ctx);
        conn->set_status(Core::Connection::Status::WRITE);
        return 1;
    }

    // -------------------- Публичный конструктор --------------------
    Server::Server(SConfig config) noexcept :
                               _epoll_fd(-1), _listen_fd(-1), _signal_fd(-1), _signal_mask{},
                               _previous_signal_mask{}, _signal_mask_set(false), _config(config),
                               _cmgr(Core::ConnectionManager(config.connection_limit)),
                               _listner(Core::Listner(config.port, &_cmgr)),
                               _tp(Core::WorkerPool(
                                   std::bind(&Server::process, this, std::placeholders::_1),
                                   &_cmgr,
                                   config.thread_config
                               )),
                               _router(Http::Router()), _parser(Http::Parser()),
                               _logger(std::make_unique<Utils::CliTLogger>("Server", config.log))
    {
        sigemptyset(&_signal_mask);
        sigaddset(&_signal_mask, SIGINT);
        sigaddset(&_signal_mask, SIGTERM);

        const int mask_status = pthread_sigmask(SIG_BLOCK, &_signal_mask, &_previous_signal_mask);
        if (mask_status != 0) {
            _logger->error("pthread_sigmask(): {}", std::strerror(mask_status));
            return;
        }
        _signal_mask_set = true;

        _signal_fd = signalfd(-1, &_signal_mask, SFD_NONBLOCK | SFD_CLOEXEC);
        if (_signal_fd == -1) {
            _logger->error("signalfd(): {}", std::strerror(errno));
            pthread_sigmask(SIG_SETMASK, &_previous_signal_mask, nullptr);
            _signal_mask_set = false;
            return;
        }

        if (_listner.set_interrupt(_signal_fd) == -1) {
            close(_signal_fd);
            _signal_fd = -1;
            pthread_sigmask(SIG_SETMASK, &_previous_signal_mask, nullptr);
            _signal_mask_set = false;
        }
    }

    Http::Router& Server::setup_routing() noexcept {
        return _router;
    }


    // -------------------- Главный цикл --------------------
    int Server::run() noexcept {
        if (_signal_fd == -1) {
            _logger->error("Signal handling is not initialized");
            return -1;
        }

        _logger->info("Server launch on port {}", _config.port);
        _tp.start();

        while (_listner.wait() == 1) {
            _tp.push(_listner.get());
        }
        _tp.stop();
        return 0;
    }

    Server::~Server() noexcept {
        _logger->info("Server shut down");
        _tp.stop();
        if (_listen_fd != -1) close(_listen_fd);
        if (_epoll_fd != -1) close(_epoll_fd);
        if (_signal_fd != -1) close(_signal_fd);
        if (_signal_mask_set) {
            const int mask_status = pthread_sigmask(SIG_SETMASK, &_previous_signal_mask, nullptr);
            if (mask_status != 0) {
                _logger->error("pthread_sigmask(SIG_SETMASK): {}", std::strerror(mask_status));
            }
        }
    }

} // namespace TuWeb
