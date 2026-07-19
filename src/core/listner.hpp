#pragma once

#include <memory>
#include <sys/epoll.h>
#include <vector>

#include "core/logger.hpp"
#include "core/connection.hpp"

namespace TuWeb {
    namespace Core {
        class Listner
        {
        private:
            int _listen_fd;
            int _epoll_fd;

            std::vector<epoll_event> _events;
            std::vector<int> _conns;

            std::unique_ptr<ITLogger> _logger;

        public:
            explicit Listner(int port) noexcept;
            Listner(const Listner &obj) = delete;
            Listner& operator=(const Listner &obj) = delete;

            int wait() noexcept;
            std::vector<int> get() noexcept;

            ~Listner();
        };
    }
}

