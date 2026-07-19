
#pragma once

#include <cstdint>
#include <memory>
#include <sys/epoll.h>
#include <vector>

#include "core/connection.hpp"
#include "core/logger.hpp"
#include "http/parser.hpp"
#include "http/router.hpp"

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

            Http::Parser _parser;
            Http::Router _router;
            std::unique_ptr<ITLogger> _logger;

            void close_connection(Connection* conn);
            int wait() noexcept;
            int set_mod(Connection* conn, EpollMod mod) noexcept;

            void process(Connection* conn) const noexcept;
        public:
            explicit EventLoop() noexcept;
            EventLoop(const EventLoop &obj) = delete;
            EventLoop& operator=(const EventLoop &obj) = delete;

            void add(std::vector<int> fds) noexcept;
            void run() noexcept;

            ~EventLoop();
        };
    }
}

