#include "server.hpp"

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <cstring>
#include <iostream>
#include <string_view>
#include <vector>

#include "http/http.hpp"
#include "http/router.hpp"

constexpr int MAX_EVENTS = 1024;
constexpr size_t READ_CHUNK = 4096;


namespace TuWeb {
    ////////////////////////////////////////////////////////////////////
    // ----------------------- Connection---------------------------- //
    ////////////////////////////////////////////////////////////////////

    Server::Connection::Connection(int client_fd) : fd(client_fd) {}

    ////////////////////////////////////////////////////////////////////
    // ------------------------- Server ----------------------------- //
    ////////////////////////////////////////////////////////////////////

    // -------------------- Приватные методы сервера --------------------
    void Server::close_connection(Connection* conn) {
        if (!conn) return;
        std::cout << "[info] closing connection fd=" << conn->fd << std::endl;
        epoll_ctl(_epoll_fd, EPOLL_CTL_DEL, conn->fd, nullptr);
        close(conn->fd);
        delete conn;
    }

    void Server::process(Server::Connection *conn) {
        std::string_view view(conn->read_buffer.data(),
                              conn->read_buffer.size());
        std::string request_headers(view.substr(0, view.find("\r\n\r\n") + 4));
        Http::Context context(request_headers);
        _router.handle(context);

        std::string sresp(context.response_to_bites());
        conn->write_buffer.assign(sresp.begin(), sresp.end());
        std::cout << "[request] fd=" << conn->fd << "\n" << request_headers << std::endl;
        
        conn->state = State::WRITING;
    }

    int Server::cread(Connection* conn) {
        bool eof = false;
        while (true) {
            size_t old_size = conn->read_buffer.size();
            conn->read_buffer.resize(old_size + READ_CHUNK);
            ssize_t n = read(conn->fd,
                             conn->read_buffer.data() + old_size,
                             READ_CHUNK);
            if (n > 0) {
                conn->read_buffer.resize(old_size + n);
                std::string_view view(conn->read_buffer.data(),
                                      conn->read_buffer.size());
                if (view.find("\r\n\r\n") != std::string_view::npos) {
                    // ----- логирование запроса -----
                    process(conn);
                    // --------------------------------

                    // Меняем маску: теперь ждём EPOLLOUT (edge-triggered)
                    epoll_event mod_ev{};
                    mod_ev.events = EPOLLOUT | EPOLLET;
                    mod_ev.data.ptr = conn;
                    if (epoll_ctl(_epoll_fd, EPOLL_CTL_MOD, conn->fd, &mod_ev) == -1) {
                        std::perror("epoll_ctl: mod to write");
                        close_connection(conn);
                        return 1;  // соединение закрыто
                    }
                    break;  // выходим из цикла чтения
                }
            } else if (n == 0) {
                eof = true;
                break;
            } else { // n == -1
                if (errno == EAGAIN || errno == EWOULDBLOCK) {
                    break;  // данных пока нет
                }
                std::perror("read");
                eof = true;
                break;
            }
        }

        if (eof) {
            close_connection(conn);
            return 1;
        }
        return 0;
    }

    void Server::cwrite(Connection* conn) {
        while (conn->write_offset < conn->write_buffer.size()) {
            ssize_t n = write(conn->fd,
                              conn->write_buffer.data() + conn->write_offset,
                              conn->write_buffer.size() - conn->write_offset);
            if (n > 0) {
                conn->write_offset += n;
            } else if (n == -1) {
                if (errno == EAGAIN || errno == EWOULDBLOCK) {
                    break; // ждём следующего EPOLLOUT
                }
                std::perror("write");
                close_connection(conn);
                return;
            }
        }

        if (conn->write_offset >= conn->write_buffer.size()) {
            std::cout << "[info] response sent to fd=" << conn->fd
                      << ", closing." << std::endl;
            close_connection(conn);
        }
    }
    // -------------------- Публичный конструктор --------------------
    Server::Server(int port) : _epoll_fd(-1), _listen_fd(-1), _port(port),
                               _router(Http::Router())
    {
        _listen_fd = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0);
        if (_listen_fd == -1) {
            std::perror("socket");
            return;
        }

        int opt = 1;
        if (setsockopt(_listen_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) == -1) {
            std::perror("setsockopt SO_REUSEADDR");
            close(_listen_fd);
            _listen_fd = -1;
            return;
        }

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = INADDR_ANY;
        addr.sin_port = htons(_port);

        if (bind(_listen_fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == -1) {
            std::perror("bind");
            close(_listen_fd);
            _listen_fd = -1;
            return;
        }

        if (listen(_listen_fd, SOMAXCONN) == -1) {
            std::perror("listen");
            close(_listen_fd);
            _listen_fd = -1;
            return;
        }

        _epoll_fd = epoll_create1(0);
        if (_epoll_fd == -1) {
            std::perror("epoll_create1");
            close(_listen_fd);
            _listen_fd = -1;
            return;
        }

        epoll_event ev{};
        ev.events = EPOLLIN;
        ev.data.fd = _listen_fd;   // для слушающего сокета используем fd
        if (epoll_ctl(_epoll_fd, EPOLL_CTL_ADD, _listen_fd, &ev) == -1) {
            std::perror("epoll_ctl: listen_fd");
            close(_epoll_fd);
            close(_listen_fd);
            _epoll_fd = -1;
            _listen_fd = -1;
            return;
        }
    }

    Http::Router& Server::setup_routing() {
        return _router;
    }


    // -------------------- Главный цикл --------------------
    int Server::run() {
        std::cout << "[info] Server launch on port " << _port << std::endl;
        // Если конструктор не смог инициализировать сервер — выходим
        if (_listen_fd == -1 || _epoll_fd == -1) {
            std::cerr << "[error] server not initialized" << std::endl;
            return 1;
        }

        std::vector<epoll_event> events(MAX_EVENTS);

        while (true) {
            int nfds = epoll_wait(_epoll_fd, events.data(), events.size(), -1);
            if (nfds == -1) {
                if (errno == EINTR) continue;
                std::perror("epoll_wait");
                break;
            }

            for (int i = 0; i < nfds; ++i) {
                // Для слушающего сокета мы положили fd, для клиентских — указатель
                if (events[i].data.fd == _listen_fd) {
                    // Принимаем все ожидающие соединения
                    while (true) {
                        sockaddr_in client_addr{};
                        socklen_t client_len = sizeof(client_addr);
                        int client_fd = accept4(_listen_fd,
                                                reinterpret_cast<sockaddr*>(&client_addr),
                                                &client_len,
                                                SOCK_NONBLOCK);
                        if (client_fd == -1) {
                            if (errno == EAGAIN || errno == EWOULDBLOCK) break;
                            std::perror("accept4");
                            break;
                        }

                        std::cout << "[info] accepted connection fd=" << client_fd << std::endl;

                        auto* conn = new Connection(client_fd);
                        epoll_event client_ev{};
                        client_ev.events = EPOLLIN | EPOLLET;
                        client_ev.data.ptr = conn;
                        if (epoll_ctl(_epoll_fd, EPOLL_CTL_ADD, client_fd, &client_ev) == -1) {
                            std::perror("epoll_ctl: add client");
                            close_connection(conn);
                            continue;
                        }
                    }
                } else {
                    // Клиентское соединение
                    auto* conn = static_cast<Connection*>(events[i].data.ptr);
                    uint32_t revents = events[i].events;

                    if (revents & (EPOLLERR | EPOLLHUP)) {
                        close_connection(conn);
                        continue;
                    }

                    if (conn->state == State::READING) {
                        if (cread(conn)) {
                            // соединение закрыто внутри cread
                            continue;
                        }
                    }

                    if (conn->state == State::WRITING) {
                        cwrite(conn);
                    }
                }
            }
        }
        return 0;
    }

    Server::~Server() {
        std::cout << "[info] Server shut down" << std::endl;
        if (_listen_fd != -1) close(_listen_fd);
        if (_epoll_fd != -1) close(_epoll_fd);
    }

} // namespace TuWeb
