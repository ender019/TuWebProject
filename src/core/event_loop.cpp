#include "core/event_loop.hpp"

#include <cerrno>
#include <cstdint>
#include <cstring>
#include <memory>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <unistd.h>
#include <utility>

#include "utils/cli_logger.hpp"

namespace TuWeb {
    namespace Core {
        ////////////////////////////////////////////////////////////////////
        // ------------------------- EventLoop -------------------------- //
        ////////////////////////////////////////////////////////////////////

        void EventLoop::close_connection(Connection* conn) noexcept {
            if (!conn) return;
            _logger->trace("closing connection fd={}", conn->get_fd());
            epoll_ctl(_epoll_fd, EPOLL_CTL_DEL, conn->get_fd(), nullptr);
            _cmgr->free(conn->get_id());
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
                if (_events[i].data.ptr == this) {
                    std::uint64_t value = 0;
                    while (::read(_wakeup_fd, &value, sizeof(value)) == -1 && errno == EINTR) {}
                    if (_stop_requested.load()) {
                        return 0;
                    }
                    continue;
                }

                // Клиентское соединение
                auto v = _cmgr->get(_events[i].data.fd);
                if (!v) {
                    _logger->error("Error get connection by id");
                    continue;
                }
                Connection* conn = v.value();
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
                    const int st = conn->write();
                    if (st == 1 && conn->keep_alive() && set_mod(conn, EpollMod::READ) == 1) {
                        conn->set_status(Core::Connection::Status::READ);
                        _conns.push_back(conn);
                    } else {
                        close_connection(conn);
                    }
                }
            }
            return 1;
        }

        int EventLoop::set_mod(Connection* conn, EpollMod mod) noexcept {
            epoll_event mod_ev{};
            mod_ev.events = (uint32_t)mod;
            mod_ev.data.fd = conn->get_id();
            if (epoll_ctl(_epoll_fd, EPOLL_CTL_MOD, conn->get_fd(), &mod_ev) == -1) {
                _logger->error("epoll_ctl(MOD, fd={}): {}", conn->get_fd(), std::strerror(errno));
                return -1;  // соединение закрыто
            }
            return 1;
        }

        void EventLoop::reset() noexcept {
            _stop_requested.store(false);

            if (_wakeup_fd == -1) {
                return;
            }

            std::uint64_t value = 0;
            while (::read(_wakeup_fd, &value, sizeof(value)) == -1 && errno == EINTR) {}
        }


        EventLoop::EventLoop(std::function<int(Connection*)> processor, ConnectionManager* cmgr) noexcept :
            _epoll_fd(-1), _wakeup_fd(-1), _events(MaxEvents), _active_conns(0),
            _stop_requested(false),
            _processor(std::move(processor)), _cmgr(cmgr),
            _logger(std::make_unique<Utils::CliTLogger>("EventLoop"))
        {
            _epoll_fd = epoll_create1(0);
            if (_epoll_fd == -1) {
                _logger->error("epoll_create1(): {}", std::strerror(errno));
                return;
            }

            _wakeup_fd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
            if (_wakeup_fd == -1) {
                _logger->error("eventfd(): {}", std::strerror(errno));
                return;
            }

            epoll_event wakeup_event{};
            wakeup_event.events = EPOLLIN;
            wakeup_event.data.ptr = this;
            if (epoll_ctl(_epoll_fd, EPOLL_CTL_ADD, _wakeup_fd, &wakeup_event) == -1) {
                _logger->error("epoll_ctl(ADD wakeup): {}", std::strerror(errno));
                close(_wakeup_fd);
                _wakeup_fd = -1;
            }
        }

        size_t EventLoop::active_connections() const noexcept {
            return _active_conns;
        }

        void EventLoop::add(std::vector<int> fds) noexcept {
            _active_conns += fds.size();
            for (auto &id: fds) {
                auto v = _cmgr->get(id);
                if (!v) {
                    _logger->error("Error while adding connection {}", id);
                    _active_conns--;
                    continue;
                }
                epoll_event client_ev{};
                client_ev.events = EPOLLIN | EPOLLET | EPOLLRDHUP;
                client_ev.data.fd = id;
                if (epoll_ctl(_epoll_fd, EPOLL_CTL_ADD, v.value()->get_fd(), &client_ev) == -1) {
                    _logger->error("epoll_ctl(ADD, fd={}): {}", v.value()->get_fd(), std::strerror(errno));
                    _cmgr->free(id);
                    _active_conns--;
                    continue;
                }
            }
        }

        void EventLoop::run() noexcept {
            if (_epoll_fd == -1 || _wakeup_fd == -1 || _stop_requested.load()) {
                return;
            }

            while (!_stop_requested.load() && wait() == 1) {
                std::vector<Connection*> ready_connections;
                ready_connections.swap(_conns);

                for (Connection* conn : ready_connections) {
                    if (conn->status() != Core::Connection::Status::READ) {
                        continue;
                    }
                    const int process_status = _processor(conn);
                    if (process_status == 1) {
                        const int st = conn->write();
                        if (st == 1) {
                            conn->set_status(Core::Connection::Status::READ);
                        } else if (st == 0 && set_mod(conn, EpollMod::WRITE) == 1) {
                            conn->set_status(Core::Connection::Status::WRITE);
                        } else if (st == -1 || !conn->keep_alive()) {
                            close_connection(conn);
                        }
                    } else if (process_status == -1) {
                        close_connection(conn);
                    }
                } 
            }
        }

        void EventLoop::stop() noexcept {
            _stop_requested.store(true);
            if (_wakeup_fd == -1) {
                return;
            }

            const std::uint64_t signal = 1;
            ssize_t result = 0;
            do {
                result = ::write(_wakeup_fd, &signal, sizeof(signal));
            } while (result == -1 && errno == EINTR);
        }

        EventLoop::~EventLoop() {
            stop();
            if (_wakeup_fd != -1) close(_wakeup_fd);
            if (_epoll_fd != -1) close(_epoll_fd);
        }
    }
}
