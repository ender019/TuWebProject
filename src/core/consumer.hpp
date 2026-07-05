#pragma once

#include <string_view>
#include <sys/epoll.h>
#include <vector>

#include "core/socket.hpp"

namespace TuWeb {
    namespace Core {
        class Consumer
        {
        private:
            int _listen_fd;
            int _epoll_fd;

            std::vector<epoll_event> _events;
            std::vector<LinkSocket*> _conns;

            void close_connection(LinkSocket* conn);

        public:
            explicit Consumer(int port) noexcept;
            Consumer(const Consumer &obj) = delete;
            Consumer& operator=(const Consumer &obj) = delete;

            int wait() noexcept;
            std::vector<LinkSocket*>& read();
            int write(LinkSocket* conn);
            int abort(LinkSocket* conn);

            ~Consumer();
        };
    }
}

