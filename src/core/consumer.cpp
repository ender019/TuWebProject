#include "core/consumer.hpp"

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <cctype>
#include <cstring>
#include <iostream>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

constexpr int MAX_EVENTS = 1024;

namespace TuWeb {
    namespace Core {
        void Consumer::close_connection(LinkSocket* conn) {
            if (!conn) return;
            std::cout << "[info] closing connection fd=" << conn->get_fd() << std::endl;
            epoll_ctl(_epoll_fd, EPOLL_CTL_DEL, conn->get_fd(), nullptr);
            delete conn;
        }

        Consumer::Consumer(int port) noexcept : _listen_fd(-1), _epoll_fd(-1), _events(MAX_EVENTS)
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
            addr.sin_port = htons(port);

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

        int Consumer::wait() noexcept {
            if (_listen_fd == -1 || _epoll_fd == -1) {
                std::cerr << "[error] server not initialized" << std::endl;
                return -1;
            }

            int nfds = epoll_wait(_epoll_fd, _events.data(), _events.size(), -1);
            if (nfds == -1) {
                if (errno == EINTR) return 0;
                std::perror("epoll_wait");
                return -1;
            }
            for (int i = 0; i < nfds; ++i) {
                // Для слушающего сокета мы положили fd, для клиентских — указатель
                if (_events[i].data.fd == _listen_fd) {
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

                        auto* conn = new LinkSocket(client_fd);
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
                    auto* conn = static_cast<LinkSocket*>(_events[i].data.ptr);
                    uint32_t r_events = _events[i].events;

                    if (r_events & (EPOLLERR | EPOLLHUP)) {
                        close_connection(conn);
                        continue;
                    }


                    if (conn->status() == Core::SocketStatus::READ) {
                        int st = conn->read();
                        if (st < 1) {
                            close_connection(conn);
                        }
                        _conns.push_back(conn);
                    } else if (conn->status() == Core::SocketStatus::WRITE) {
                        int st = conn->write();
                        if (st == -1 || st == 1) {
                            close_connection(conn);
                        }
                    }
                }
            }
            return 1;
        }

        std::vector<LinkSocket*>& Consumer::read() {
            return _conns;
        }

        int Consumer::write(LinkSocket* conn) {
            epoll_event mod_ev{};
            mod_ev.events = EPOLLOUT | EPOLLET;
            mod_ev.data.ptr = conn;
            if (epoll_ctl(_epoll_fd, EPOLL_CTL_MOD, conn->get_fd(), &mod_ev) == -1) {
                std::perror("epoll_ctl: mod to write");
                close_connection(conn);
                return -1;  // соединение закрыто
            }
            return 1;
        }

        int Consumer::abort(LinkSocket* conn) {
            close_connection(conn);
            return 0;
        }

        Consumer::~Consumer() {
            std::cout << "[info] Server shut down" << std::endl;
            if (_listen_fd != -1) close(_listen_fd);
            if (_epoll_fd != -1) close(_epoll_fd);
        }
    }
}


