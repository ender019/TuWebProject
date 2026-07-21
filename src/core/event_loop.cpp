#include "core/event_loop.hpp"

#include <cstring>
#include <sys/epoll.h>
#include <unistd.h>

namespace TuWeb {
    namespace Core {
        void EventLoop::close_connection(Connection* conn) noexcept {
            if (!conn) return;
            _logger->trace("closing connection fd={}", conn->get_fd());
            epoll_ctl(_epoll_fd, EPOLL_CTL_DEL, conn->get_fd(), nullptr);
            delete conn;
            _active_conns--;
        }

        int EventLoop::wait() noexcept {
            if (_epoll_fd == -1) {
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
                // Клиентское соединение
                auto* conn = static_cast<Connection*>(_events[i].data.ptr);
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
                if (conn->status() == Core::Connection::Status::READ) {
                    _conns.push_back(conn);
                } else if (conn->status() == Core::Connection::Status::WRITE) {
                    int st = conn->write();
                    if (st != 0) {
                        close_connection(conn);
                    }
                }
            }
            return 1;
        }

        int EventLoop::set_mod(Connection* conn, EpollMod mod) noexcept {
            epoll_event mod_ev{};
            mod_ev.events = (uint32_t)mod;
            mod_ev.data.ptr = conn;
            if (epoll_ctl(_epoll_fd, EPOLL_CTL_MOD, conn->get_fd(), &mod_ev) == -1) {
                _logger->error("epoll_ctl(MOD, fd={}): {}", conn->get_fd(), std::strerror(errno));
                close_connection(conn);
                return -1;  // соединение закрыто
            }
            return 1;
        }


        EventLoop::EventLoop(std::function<int(Connection*)> processor) noexcept :
            _epoll_fd(-1), _active_conns(0), _processor(processor)
        {
            _epoll_fd = epoll_create1(0);
            if (_epoll_fd == -1) {
                _logger->error("epoll_create1(): {}", std::strerror(errno));
                return;
            }
        }

        size_t EventLoop::active_connections() const noexcept {
            return _active_conns;
        }

        void EventLoop::add(std::vector<int> fds) noexcept {
            _active_conns += fds.size();
            for (auto &client_fd: fds) {
                auto* conn = new Connection(client_fd);
                epoll_event client_ev{};
                client_ev.events = EPOLLIN | EPOLLET | EPOLLRDHUP;
                client_ev.data.ptr = conn;
                if (epoll_ctl(_epoll_fd, EPOLL_CTL_ADD, client_fd, &client_ev) == -1) {
                    _logger->error("epoll_ctl(ADD, fd={}): {}", client_fd, std::strerror(errno));
                    close_connection(conn);
                    continue;
                }
            }
        }

        void EventLoop::run() noexcept {
            while (wait() == 1) {
                for (auto& conn : _conns) {
                    if (conn->status() != Core::Connection::Status::READ) {
                        continue;
                    }
                    if (_processor(conn) != 1) {
                        close_connection(conn);
                        continue;
                    }
                    set_mod(conn, EpollMod::WRITE);
                } 
            }
        }

        EventLoop::~EventLoop() {
            if (_epoll_fd != -1) close(_epoll_fd);
        }
    }
}

