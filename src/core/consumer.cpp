#include "core/consumer.hpp"

#include <arpa/inet.h>
#include <cerrno>
#include <cstring>
#include <errno.h>
#include <memory>
#include <netinet/in.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <vector>

#include "core/socket.hpp"
#include "utils/cli_logger.hpp"

constexpr int MAX_EVENTS = 1024;

namespace TuWeb {
    namespace Core {
        void Consumer::close_connection(LinkSocket* conn) {
            if (!conn) return;
            _logger->trace("closing connection fd={}", conn->get_fd());
            epoll_ctl(_epoll_fd, EPOLL_CTL_DEL, conn->get_fd(), nullptr);
            delete conn;
        }

        Consumer::Consumer(int port) noexcept :
            _listen_fd(-1), _epoll_fd(-1), _events(MAX_EVENTS),
            _logger(std::make_unique<Utils::CliTLogger>("Consumer"))
        {
            _listen_fd = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0);
            if (_listen_fd == -1) {
                _logger->error("socket(): {}", std::strerror(errno));
                return;
            }

            int opt = 1;
            if (setsockopt(_listen_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) == -1) {
                _logger->error("setsockopt(SO_REUSEADDR): {}", std::strerror(errno));
                close(_listen_fd);
                _listen_fd = -1;
                return;
            }

            sockaddr_in addr{};
            addr.sin_family = AF_INET;
            addr.sin_addr.s_addr = INADDR_ANY;
            addr.sin_port = htons(port);

            if (bind(_listen_fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == -1) {
                _logger->error("bind(): {}", std::strerror(errno));
                close(_listen_fd);
                _listen_fd = -1;
                return;
            }

            if (listen(_listen_fd, SOMAXCONN) == -1) {
                _logger->error("listen(): {}", std::strerror(errno));
                close(_listen_fd);
                _listen_fd = -1;
                return;
            }

            _epoll_fd = epoll_create1(0);
            if (_epoll_fd == -1) {
                _logger->error("epoll_create1(): {}", std::strerror(errno));
                close(_listen_fd);
                _listen_fd = -1;
                return;
            }

            epoll_event ev{};
            ev.events = EPOLLIN;
            ev.data.fd = _listen_fd;   // для слушающего сокета используем fd
            if (epoll_ctl(_epoll_fd, EPOLL_CTL_ADD, _listen_fd, &ev) == -1) {
                _logger->error("epoll_ctl(ADD, listen_fd): {}", std::strerror(errno));
                close(_epoll_fd);
                close(_listen_fd);
                _epoll_fd = -1;
                _listen_fd = -1;
                return;
            }
        }

        int Consumer::wait() noexcept {
            if (_listen_fd == -1 || _epoll_fd == -1) {
                _logger->error("server is not initialized");
                return -1;
            }

            int nfds = epoll_wait(_epoll_fd, _events.data(), _events.size(), -1);
            if (nfds == -1) {
                if (errno == EINTR) return 0;
                _logger->error("epoll_wait(): {}", std::strerror(errno));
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
                            if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EMFILE) break;
                            _logger->error("accept4(): {}", std::strerror(errno));
                            break;
                        }

                        _logger->trace("Accepted connection (fd={})", client_fd);

                        auto* conn = new LinkSocket(client_fd);
                        epoll_event client_ev{};
                        client_ev.events = EPOLLIN | EPOLLET | EPOLLRDHUP;
                        client_ev.data.ptr = conn;
                        if (epoll_ctl(_epoll_fd, EPOLL_CTL_ADD, client_fd, &client_ev) == -1) {
                            _logger->error("epoll_ctl(ADD, fd={}): {}", client_fd, std::strerror(errno));
                            close_connection(conn);
                            continue;
                        }
                    }
                } else {
                    // Клиентское соединение
                    auto* conn = static_cast<LinkSocket*>(_events[i].data.ptr);
                    uint32_t r_events = _events[i].events;

                    if (r_events & (EPOLLERR | EPOLLHUP | EPOLLRDHUP)) {
                        close_connection(conn);
                        continue;
                    }

                    int st = conn->read();
                    if (st < 1) {
                        close_connection(conn);
                        continue;
                    }
                    if (conn->status() == Core::SocketStatus::READ) {
                        _conns.push_back(conn);
                    } else if (conn->status() == Core::SocketStatus::WRITE) {
                        int st = conn->write();
                        if (st != 0) {
                            close_connection(conn);
                        }
                    } 
                }
            }
            return 1;
        }

        std::vector<LinkSocket*> Consumer::read() noexcept {
            std::vector<LinkSocket*> result;
            result.swap(_conns);
            return result;
        }

        int Consumer::write(LinkSocket* conn) noexcept {
            epoll_event mod_ev{};
            mod_ev.events = EPOLLOUT | EPOLLET | EPOLLRDHUP;
            mod_ev.data.ptr = conn;
            if (epoll_ctl(_epoll_fd, EPOLL_CTL_MOD, conn->get_fd(), &mod_ev) == -1) {
                _logger->error("epoll_ctl(MOD, fd={}): {}", conn->get_fd(), std::strerror(errno));
                close_connection(conn);
                return -1;  // соединение закрыто
            }
            return 1;
        }

        int Consumer::abort(LinkSocket* conn) noexcept {
            close_connection(conn);
            return 0;
        }

        Consumer::~Consumer() {
            _logger->info("Server shut down");
            if (_listen_fd != -1) close(_listen_fd);
            if (_epoll_fd != -1) close(_epoll_fd);
        }
    }
}


