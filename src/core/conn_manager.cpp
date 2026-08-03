#include "core/conn_manager.hpp"

#include <cstddef>
#include <optional>
#include <sys/resource.h>

#include "core/connection.hpp"

namespace TuWeb {
    namespace Core {

        ConnectionManager::ConnectionManager(size_t limit) noexcept:
            _limit(limit), _size(0), _used(_limit, false)
        {
            rlimit lim;
            if (getrlimit(RLIMIT_NOFILE, &lim) != -1 && lim.rlim_cur < _limit + 30) {
                _limit = lim.rlim_cur - 30;
            }
            _pool.reserve(_limit);
        }

        size_t ConnectionManager::capacity() const noexcept {
            return _pool.size();
        }

        size_t ConnectionManager::limit() const noexcept {
            return _limit;
        }

        size_t ConnectionManager::count_free() const noexcept {
            return _limit - _size;
        }

        std::optional<Connection*> ConnectionManager::get(int id) const noexcept {
            if (id < 0 || (size_t)id >= _pool.size() || !_used[id]) { return std::nullopt; }
            return _pool[id].get();
        }

        int ConnectionManager::create(int fd) noexcept {
            if (_size == _limit) return -2;
            int id = 0;
            try {
                if (_size >= _pool.size()) {
                    id = _size;
                    _pool.push_back(std::make_unique<Connection>(id));
                } else {
                    while ((size_t)id < _pool.size() && _used[id]) id++;
                }
            } catch (...) {
                return -1;
            }
            if (_pool[id]->open(fd) == -1) { return -1; }
            _used[id] = true;
            _size++;
            return id;
        }
        
        void ConnectionManager::process_closed() noexcept {
            for (size_t i = 0; i < _pool.size(); i++) {
                if (_used[i] && _pool[i]->status() == Connection::Status::CLOSE) {
                    _used[i] = false;
                    _size--;
                }
            }
        }

        void ConnectionManager::free(int id) noexcept {
            if (id < 0 || (size_t)id >= _pool.size() || !_used[id]) { return; }
            _pool[id]->close();
            _used[id] = false;
            _size--;
        }
    }
}

