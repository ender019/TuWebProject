#include "server.hpp"

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <iostream>
#include <string_view>

#include "core/consumer.hpp"
#include "core/socket.hpp"
#include "http/http.hpp"
#include "http/router.hpp"

namespace TuWeb {

    ////////////////////////////////////////////////////////////////////
    // ------------------------- Server ----------------------------- //
    ////////////////////////////////////////////////////////////////////

    // -------------------- Приватные методы сервера --------------------

    void Server::process(Core::LinkSocket *conn) {
        Http::Context context(conn);
        if (!context.has_error()) {
            _router.handle(context);
        }

        conn->set_output(context.response_to_bites());
        std::cout << "[request] fd=" << conn->get_fd() << "\n"
                  << conn->get_input()
                  << std::endl;
    }

    // -------------------- Публичный конструктор --------------------
    Server::Server(int port) : _epoll_fd(-1), _listen_fd(-1), _port(port),
                               _consumer(Core::Consumer(_port)), _router(Http::Router())
    {}

    Http::Router& Server::setup_routing() {
        return _router;
    }


    // -------------------- Главный цикл --------------------
    int Server::run() {
        std::cout << "[info] Server launch on port " << _port << std::endl;
        // Если конструктор не смог инициализировать сервер — выходим

        while (true) {
            if (_consumer.wait() == -1) break;
            auto& conns = _consumer.read();
            for (auto& el : conns) {
                std::string_view request = el->get_input();
                const int request_state = Http::Context::check_valid(request);
                if (request_state == 0) {
                    continue;
                }

                process(el);
            } 
            conns.clear();
        }
        return 0;
    }

    Server::~Server() {
        std::cout << "[info] Server shut down" << std::endl;
        if (_listen_fd != -1) close(_listen_fd);
        if (_epoll_fd != -1) close(_epoll_fd);
    }

} // namespace TuWeb
