#include "server/server.hpp"

#include <arpa/inet.h>
#include <csignal>
#include <functional>
#include <memory>
#include <netinet/in.h>
#include <string>
#include <sys/epoll.h>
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
    Server::Server(SConfig config) : _epoll_fd(-1), _listen_fd(-1), _config(config),
                               _cmgr(Core::ConnectionManager(config.connection_limit)), _listner(Core::Listner(config.port, &_cmgr)),
                               _tp(Core::WorkerPool(std::bind(&Server::process, this, std::placeholders::_1), &_cmgr, config.thread_config)),
                               _router(Http::Router()), _parser(Http::Parser()),
                               _logger(std::make_unique<Utils::CliTLogger>("Server", config.log))
    {
        std::signal(SIGINT, [](int){});
    }

    Http::Router& Server::setup_routing() {
        return _router;
    }


    // -------------------- Главный цикл --------------------
    int Server::run() {
        _logger->info("Server launch on port {}", _config.port);
        _tp.start();

        while (_listner.wait() == 1) {
            _tp.push(_listner.get());
        }
        _tp.stop();
        return 0;
    }

    Server::~Server() {
        _logger->info("Server shut down");
        std::signal(SIGINT, SIG_DFL);
        _tp.stop();
        if (_listen_fd != -1) close(_listen_fd);
        if (_epoll_fd != -1) close(_epoll_fd);
    }

} // namespace TuWeb
