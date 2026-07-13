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
        auto v = _parser.parse(conn->get_input());
        if (v.index() == 1) {
            auto err = std::get_if<std::string>(&v);
            conn->set_output(_parser.error(std::move(*err)));
            return;
        }
        auto req = std::get_if<Http::Request>(&v);
        Http::Context context(std::move(*req));
        if (!context.has_error()) {
            _router.handle(context);
        }

        conn->set_output(_parser.build(context.response()));
        _logger->trace("[request] fd{}\n{}", conn->get_fd(), conn->get_input());
    }

    // -------------------- Публичный конструктор --------------------
    Server::Server(int port) : _epoll_fd(-1), _listen_fd(-1), _port(port),
                               _logger(std::make_unique<Utils::CliTLogger>("Server")),
                               _consumer(Core::Consumer(_port)), _tp(Core::ThreadPool()),
                               _router(Http::Router()), _parser(Http::Parser())
    {}

    Http::Router& Server::setup_routing() {
        return _router;
    }


    // -------------------- Главный цикл --------------------
    int Server::run() {
        _logger->info("Server launch on port {}", _port);
        _tp.start();

        while (true) {
            if (_consumer.wait() == -1) break;
            auto conns = _consumer.read();
            for (auto& el : conns) {
                std::string_view request = el->get_input();
                const int request_state = _parser.check(request);
                if (request_state == 0) {
                    continue;
                }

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

