
#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <sys/epoll.h>
#include <vector>

#include "core/connection.hpp"
#include "core/logger.hpp"

namespace TuWeb {
    namespace Core {
        class EventLoop
        {
        private:
            enum class EpollMod: uint32_t {
                READ = EPOLLIN | EPOLLET | EPOLLRDHUP,
                WRITE = EPOLLOUT | EPOLLET | EPOLLRDHUP,
            };

            int _epoll_fd;
            std::vector<epoll_event> _events;
            std::vector<Connection*> _conns;
            std::atomic<size_t> _active_conns;

            std::function<int(Connection*)> _processor;
            std::unique_ptr<ITLogger> _logger;

            void close_connection(Connection* conn) noexcept;
            int wait() noexcept;
            int set_mod(Connection* conn, EpollMod mod) noexcept;

            void process(Connection* conn) const noexcept;
        public:
            explicit EventLoop(std::function<int(Connection*)> processor) noexcept;
            EventLoop(const EventLoop &obj) = delete;
            EventLoop& operator=(const EventLoop &obj) = delete;

            size_t active_connections() const noexcept;
            void add(std::vector<int> fds) noexcept;
            void run() noexcept;

            ~EventLoop();
        };
    }
}

