#include "core/conn_manager.hpp"

#include <cstddef>
#include <mutex>
#include <optional>
#include <sys/eventfd.h>
#include <sys/resource.h>
#include <unistd.h>

#include "core/connection.hpp"

namespace TuWeb {
    namespace Core {

        int ConnectionManager::signal() noexcept {
            const std::uint64_t value = 1;

            while (true) {
                const ssize_t written = ::write(
                    _event_fd,
                    &value,
                    sizeof(value)
                );

                if (written == sizeof(value)) { return 1; }
                if (written == -1 && errno == EINTR) { continue; }

                return -1;
            }
        }

        ConnectionManager::ConnectionManager(size_t limit) noexcept:
            _limit(limit), _size(0), _accept(false), _event_fd(-1)
        {
            // rlimit lim;
            // if (getrlimit(RLIMIT_NOFILE, &lim) != -1 && lim.rlim_cur < _limit + 30) {
            //     limit = std::min(limit, lim.rlim_cur);
            //     _limit = lim.rlim_cur - 30;
            // }
            _pool.reserve(limit);
            _event_fd = ::eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
            signal();
        }

        size_t ConnectionManager::capacity() const noexcept {
            return _pool.size();
        }

        size_t ConnectionManager::limit() const noexcept {
            return _limit;
        }

        size_t ConnectionManager::count_free() const noexcept {
            return _limit - _size.load();
        }

        int ConnectionManager::event() const noexcept {
            return _event_fd;
        }

        int ConnectionManager::accept() noexcept {
            std::uint64_t counter{};

            while (true) {
                const ssize_t bytes = ::read(_event_fd, &counter, sizeof(counter));

                if (bytes == sizeof(counter)) {
                    _accept.store(true);
                    return counter;
                }
                if (bytes == -1 && errno == EINTR) { continue; }

                return -1;
            }
        }

        std::optional<Connection*> ConnectionManager::get(int id) const noexcept {
            if (id < 0 || (size_t)id >= _pool.size() || !_pool[id]->is_open()) { return std::nullopt; }
            return _pool[id].get();
        }

        int ConnectionManager::create(int fd) noexcept {
            std::lock_guard lock(_cmtx);
            size_t size = _size.load();
            if (size >= _limit) return -1;
            int id = 0;
            try {
                if (size >= _pool.size()) {
                    id = size;
                    _pool.push_back(std::make_unique<Connection>(id));
                } else {
                    while ((size_t)id < _pool.size() && _pool[id]->is_open()) id++;
                }
            } catch (...) {
                return -1;
            }
            if (_pool[id]->open(fd) == -1) { return -1; }
            _size.fetch_add(1);
            return id;
        }

        void ConnectionManager::free(int id) noexcept {
            if (id < 0 || (size_t)id >= _pool.size() || !_pool[id]->is_open()) { return; }
            _pool[id]->close();
            _size.fetch_sub(1);
            if (_accept.exchange(false)) { signal(); }
        }

        ConnectionManager::~ConnectionManager() noexcept {
            if (_event_fd != -1) { close(_event_fd); }
        }
    }
}

