#pragma once

#include <atomic>
#include <cstddef>
#include <memory>
#include <mutex>
#include <optional>
#include <vector>

#include "core/connection.hpp"

namespace TuWeb {
    namespace Core {
        class ConnectionManager
        {
        private:
            size_t _limit;
            std::atomic_size_t _size;

            std::vector<std::unique_ptr<Connection>> _pool;

            std::mutex _cmtx;
            std::atomic_bool _accept;
            int _event_fd;

            int signal() noexcept;

        public:
            explicit ConnectionManager(size_t limit = 1024) noexcept;
            ConnectionManager(const ConnectionManager& obj) = delete;
            ConnectionManager& operator=(const ConnectionManager& obj) = delete;

            size_t capacity() const noexcept;
            size_t limit() const noexcept;
            size_t count_free() const noexcept;
            int event() const noexcept;
            int accept() noexcept;

            std::optional<Connection*> get(int id) const noexcept;
            int create(int fd) noexcept;
            void free(int id) noexcept;

            ~ConnectionManager() noexcept;
        };
    }
}

