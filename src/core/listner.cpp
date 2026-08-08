#include "core/listner.hpp"

#include <arpa/inet.h>
#include <cerrno>
#include <cstring>
#include <errno.h>
#include <memory>
#include <netinet/in.h>
#include <sys/epoll.h>
#include <sys/signalfd.h>
#include <sys/socket.h>
#include <unistd.h>

#include <vector>

#include "utils/cli_logger.hpp"

namespace TuWeb {
    namespace Core {

        ////////////////////////////////////////////////////////////////////
        // -------------------------- Listner --------------------------- //
        ////////////////////////////////////////////////////////////////////

        Listner::Listner(int port, ConnectionManager* cmgr) noexcept :
            _listen_fd(-1), _conn_fd(-1), _epoll_fd(-1), _signal_fd(-1), _ready(false),
            _events(MaxEvents), _cmgr(cmgr),
            _logger(std::make_unique<Utils::CliTLogger>("Listner"))
        {
            _conn_fd = _cmgr->event();
            if (_conn_fd == -1) { return; }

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
            // ev.events = EPOLLIN;
            // ev.data.fd = _listen_fd;   // для слушающего сокета используем fd
            // if (epoll_ctl(_epoll_fd, EPOLL_CTL_ADD, _listen_fd, &ev) == -1) {
            //     _logger->error("epoll_ctl(ADD, listen_fd): {}", std::strerror(errno));
            //     close(_epoll_fd);
            //     close(_listen_fd);
            //     _epoll_fd = -1;
            //     _listen_fd = -1;
            //     return;
            // }

            ev.events = EPOLLIN;
            ev.data.fd = _conn_fd;   // для слушающего сокета используем fd
            if (epoll_ctl(_epoll_fd, EPOLL_CTL_ADD, _conn_fd, &ev) == -1) {
                _logger->error("epoll_ctl(ADD, conn_fd): {}", std::strerror(errno));
                close(_epoll_fd);
                close(_listen_fd);
                _epoll_fd = -1;
                _listen_fd = -1;
                return;
            }
            _logger->debug("Listner ready to start");
        }

        int Listner::set_interrupt(int signal_fd) noexcept {
            if (_epoll_fd == -1 || signal_fd == -1) { return -1; }
            _signal_fd = signal_fd;

            epoll_event ev{};
            ev.events = EPOLLIN;
            ev.data.fd = _signal_fd;
            if (epoll_ctl(_epoll_fd, EPOLL_CTL_ADD, _signal_fd, &ev) == -1) {
                _logger->error("epoll_ctl(ADD, signal_fd): {}", std::strerror(errno));
                _signal_fd = -1;
                return -1;
            }
            return 1;
        }

        int Listner::wait() noexcept {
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

            bool stop_requested = false;
            for (int i = 0; i < nfds; ++i) {
                // Для слушающего сокета мы положили fd, для клиентских — указатель
                if (_events[i].data.fd == _listen_fd) {
                    _ready |= 1;
                } else if (_events[i].data.fd == _conn_fd) {
                    if (_cmgr->accept() == -1) {
                        _logger->warn("Error accept connection manager signal");
                        return -1;
                    }
                    if (_ready >= 2) continue;
                    epoll_event ev{};
                    ev.events = EPOLLIN;
                    ev.data.fd = _listen_fd;   // для слушающего сокета используем fd
                    if (epoll_ctl(_epoll_fd, EPOLL_CTL_ADD, _listen_fd, &ev) == -1) {
                        _logger->error("epoll_ctl(ADD, listen_fd): {}", std::strerror(errno));
                        return -1;
                    }
                    _ready |= 2;
                } else if (_events[i].data.fd == _signal_fd) {
                    while (true) {
                        signalfd_siginfo signal_info{};
                        const ssize_t bytes = ::read(_signal_fd, &signal_info, sizeof(signal_info));
                        if (bytes == sizeof(signal_info)) {
                            stop_requested = true;
                            continue;
                        }
                        if (bytes == -1 && errno == EINTR) continue;
                        if (bytes == -1 && errno == EAGAIN) break;

                        _logger->error("read(signal_fd): {}", std::strerror(errno));
                        return -1;
                    }
                } else {
                    _logger->warn("Unknown socket event");
                }
            }

            if (stop_requested) return 0;

            // Принимаем все ожидающие соединения
            while (_ready == 3) {
                sockaddr_in client_addr{};
                socklen_t client_len = sizeof(client_addr);
                int client_fd = accept4(_listen_fd,
                                        reinterpret_cast<sockaddr*>(&client_addr),
                                        &client_len,
                                        SOCK_NONBLOCK);
                if (client_fd == -1) {
                    if (errno == EMFILE) {
                        _ready = 1;
                        if (_cmgr->accept() == -1) {
                            _logger->warn("Error accept signal");
                            return -1;
                        }
                        if (epoll_ctl(_epoll_fd, EPOLL_CTL_DEL, _listen_fd, nullptr) == -1) {
                            _logger->error("epoll_ctl(DEL, listen_fd): {}", std::strerror(errno));
                            return -1;
                        }
                    } else if (errno == EWOULDBLOCK || errno == EAGAIN) {
                        _ready = 2;
                    } else {
                        _logger->error("accept4(): {}", std::strerror(errno));
                    }
                    break;
                }
                int id = _cmgr->create(client_fd);
                if (id < 0) {
                    _logger->error("Error create connection");
                    close(client_fd);
                    continue;
                }
                if (_cmgr->count_free() == 0) {
                    _ready = 1;
                    if (_cmgr->accept() == -1) {
                        _logger->warn("Error accept signal");
                        return -1;
                    }
                    if (epoll_ctl(_epoll_fd, EPOLL_CTL_DEL, _listen_fd, nullptr) == -1) {
                        _logger->error("epoll_ctl(DEL, listen_fd): {}", std::strerror(errno));
                        return -1;
                    }
                    break;
                }
                _conns.push_back(id);

                _logger->trace("Accepted connection (fd={})", client_fd);
            }
            return 1;
        }

        std::vector<int> Listner::get() noexcept {
            std::vector<int> result;
            result.swap(_conns);
            return result;
        }

        Listner::~Listner() {
            _logger->debug("Listner shut down");
            if (_listen_fd != -1) close(_listen_fd);
            if (_epoll_fd != -1) close(_epoll_fd);
        }
    }
}
