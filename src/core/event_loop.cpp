#include "core/event_loop.hpp"

#include <cstring>
#include <sys/epoll.h>
#include <unistd.h>

namespace TuWeb {
    namespace Core {
        void EventLoop::close_connection(Connection* conn) noexcept{
            if (!conn) return;
            _logger->trace("closing connection fd={}", conn->get_fd());
            epoll_ctl(_epoll_fd, EPOLL_CTL_DEL, conn->get_fd(), nullptr);
            delete conn;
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
            mod_ev.events = mod;
            mod_ev.data.ptr = conn;
            if (epoll_ctl(_epoll_fd, EPOLL_CTL_MOD, conn->get_fd(), &mod_ev) == -1) {
                _logger->error("epoll_ctl(MOD, fd={}): {}", conn->get_fd(), std::strerror(errno));
                close_connection(conn);
                return -1;  // соединение закрыто
            }
            return 1;
        }


        void EventLoop::process(Connection* conn) noexcept {
            _logger->trace("[request] fd{}\n{}", conn->get_fd(), conn->get_input());
            auto v = _parser.parse(conn->get_input());
            if (v.index() == 1) {
                auto err = std::get_if<std::string>(&v);
                conn->set_output(_parser.error(std::move(*err)));
                _logger->warn("Incorrect request: {}", err);
                close_connection(conn);
                return;
            }
            auto req = std::get_if<Http::Request>(&v);
            Http::Context context(std::move(*req));
            if (!context.has_error()) {
    //            _logger->info("handle {}", context.get_path());
                _router.handle(context);
            }

            _logger->debug("handled {}", context.get_path());
            conn->set_output(_parser.build(context.response()));
        }


        EventLoop::EventLoop() noexcept: _epoll_fd(-1)
        {
            _epoll_fd = epoll_create1(0);
            if (_epoll_fd == -1) {
                _logger->error("epoll_create1(): {}", std::strerror(errno));
                return;
            }
        }

        void EventLoop::add(std::vector<int> fds) noexcept {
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
            while (true) {
                wait();
                for (auto& el : _conns) {
                    if (el->status() != Core::Connection::Status::READ) {
                        continue;
                    }
                    std::string_view request = el->get_input();
                    const int request_state = _parser.check(request);
                    if (request_state == 0) {
                        continue;
                    }
                    _logger->debug("Process socket {}", el->get_fd());

                    el->set_status(Core::Connection::Status::PROCESS);
                    process(el);
                    el->set_status(Core::Connection::Status::WRITE);
                    set_mod(el, EpollMod::WRITE);
                } 
            }
        }

        EventLoop::~EventLoop() {
            if (_epoll_fd != -1) close(_epoll_fd);
        }
    }
}

