#include "server/server.hpp"

#include <arpa/inet.h>
#include <functional>
#include <memory>
#include <netinet/in.h>
#include <string>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <string_view>

#include "core/consumer.hpp"
#include "core/logger.hpp"
#include "core/socket.hpp"
#include "http/context.hpp"
#include "http/http.hpp"
#include "http/parser.hpp"
#include "http/router.hpp"
#include "utils/cli_logger.hpp"

namespace TuWeb {

    ////////////////////////////////////////////////////////////////////
    // ------------------------- Server ----------------------------- //
    ////////////////////////////////////////////////////////////////////

    // -------------------- Приватные методы сервера --------------------

    void Server::process(Core::LinkSocket *conn) {
        _logger->trace("[request] fd{}\n{}", conn->get_fd(), conn->get_input());
        auto v = _parser.parse(conn->get_input());
        if (v.index() == 1) {
            auto err = std::get_if<std::string>(&v);
            conn->set_output(_parser.error(std::move(*err)));
            _logger->warn("Incorrect request: {}", err);
            return;
        }
        auto req = std::get_if<Http::Request>(&v);
        Http::Context context(std::move(*req));
        if (!context.has_error()) {
            _logger->info("handle {}", context.get_path());
            _router.handle(context);
        }

        _logger->debug("handled {}", context.get_path());
        conn->set_output(_parser.build(context.response()));
        conn->write();
    }

    // -------------------- Публичный конструктор --------------------
    Server:: Server(HttpServer::SConfig config) : _epoll_fd(-1), _listen_fd(-1), _config(config),
                               _logger(std::make_unique<Utils::CliTLogger>("Server", config.log)),
                               _consumer(Core::Consumer(config.port)), _tp(Core::ThreadPool(config.thread_config)),
                               _router(Http::Router()), _parser(Http::Parser())
    {}

    Http::Router& Server::setup_routing() {
        return _router;
    }


    // -------------------- Главный цикл --------------------
    int Server::run() {
        _logger->info("Server launch on port {}", _config.port);
        _tp.start();

        while (true) {
            if (_consumer.wait() == -1) break;
            _logger->trace("Read updates");
            auto conns = _consumer.read();
            for (auto& el : conns) {
                if (el->status() != Core::SocketStatus::READ) {
                    continue;
                }
                std::string_view request = el->get_input();
                const int request_state = _parser.check(request);
                if (request_state == 0) {
                    continue;
                }
                _logger->debug("Process socket {}", el->get_fd());

                el->set_status(Core::SocketStatus::PROCESS);
                _tp.add_task(std::bind(&Server::process, this, el));
                _consumer.write(el);
            } 
        }

        _tp.stop();
        return 0;
    }

    Server::~Server() {
        _logger->info("Server shut down");
        _tp.stop();
        if (_listen_fd != -1) close(_listen_fd);
        if (_epoll_fd != -1) close(_epoll_fd);
    }

} // namespace TuWeb

