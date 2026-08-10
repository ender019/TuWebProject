#include "core/threadpool.hpp"

#include <algorithm>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <memory>
#include <mutex>
#include <sys/eventfd.h>
#include <thread>
#include <unistd.h>
#include <vector>

#include "core/event_loop.hpp"
#include "utils/cli_logger.hpp"

namespace TuWeb {
    namespace Core {
        ////////////////////////////////////////////////////////////////////
        // ------------------------ ThreadPool --------------------------- //
        ////////////////////////////////////////////////////////////////////

        void ThreadPool::worker() {
            while (true) {
                std::function<void()> task;

                _logger->trace("Thread {} - wait task", std::this_thread::get_id());
                {
                    std::unique_lock lock(_mtx);

                    _cv.wait(lock, [this] {
                        return !_active || !_tasks.empty();
                    });

                    if (!_active && _tasks.empty())
                        return;

                    task = std::move(_tasks.front());
                    _tasks.pop();
                }

                _logger->debug("Thread {} - execute task", std::this_thread::get_id());
                task();
            }
        }

        ThreadPool::ThreadPool(TPConfig cfg) noexcept :
            _config(cfg), _active(false),
            _logger(std::make_unique<Utils::CliTLogger>("ThreadPool", cfg.log))
        {
            size_t cap = cfg.thread_amount;
            size_t mx = std::thread::hardware_concurrency();
            if (cap == 0) {
                cap = mx;
            }
            _config.thread_amount = std::min(cap, std::max<size_t>(mx, 1));
            _logger->trace("Result threads amount is {}", _config.thread_amount);
        }

        size_t ThreadPool::size() const noexcept {
            return _config.thread_amount;
        }

        void ThreadPool::add_task(std::function<void()> task) noexcept {
            {
                std::lock_guard lock(_mtx);
                _tasks.push(std::move(task));
            }
            _logger->debug("Task added");
            _cv.notify_one();
        }

        void ThreadPool::start() noexcept {
            std::lock_guard lock(_mtx);
            if (_active) {
                return;
            }

            _active = true;
            for (size_t i = 0; i < _config.thread_amount; ++i) {
                _threads.emplace_back(&ThreadPool::worker, this);
            }
            _logger->debug("Pool started with {} threads", _config.thread_amount);
        }

        void ThreadPool::stop() noexcept {
            {
                std::lock_guard lock(_mtx);
                if (!_active && _threads.empty()) {
                    return;
                }
                _active = false;
            }
            _cv.notify_all();

            for (auto &el: _threads) {
                if (el.joinable()) { el.join(); }
            }

            _threads.clear();
            _logger->info("Pool stoped");
        }

        ThreadPool::~ThreadPool() noexcept {
            stop();
        }


        ////////////////////////////////////////////////////////////////////
        // ------------------------ WorkerPool --------------------------- //
        ////////////////////////////////////////////////////////////////////

        WorkerPool::WorkerPool(std::function<int(Connection*)> _prc, ConnectionManager* cmgr, WPConfig cfg) noexcept :
            _config(cfg), _wakeup_fd(-1), _active(false),
            _logger(std::make_unique<Utils::CliTLogger>("WorkerPool", cfg.log))
        {
            size_t cap = cfg.thread_amount;
            size_t mx = std::thread::hardware_concurrency();
            if (cap == 0) {
                cap = mx;
            }
            _config.thread_amount = std::min(cap, std::max<size_t>(mx, 1));
            _logger->trace("Result threads amount is {}", _config.thread_amount);

            _wakeup_fd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC | EFD_SEMAPHORE);
            if (_wakeup_fd == -1) {
                _logger->error("eventfd(): {}", std::strerror(errno));
                return;
            }

            for (size_t i = 0; i < _config.thread_amount; ++i) {
                _loops.push_back(std::make_unique<EventLoop>(_prc, cmgr));
            }
        }

        size_t WorkerPool::size() const noexcept {
            return _config.thread_amount;
        }

        void WorkerPool::push(std::vector<int> idx) noexcept {
            if (idx.empty()) return;
            int pc = idx.size() / _config.thread_amount + 1;
            int po = idx.size() % _config.thread_amount;
            auto begin = idx.begin();
            // std::vector<size_t> load(_config.thread_amount);
            for (size_t i = 0; i < _config.thread_amount; ++i) {
                if (i == (size_t)po) pc--;
                // load[i] = _loops[i]->active_connections();
                _loops[i]->add(std::vector(begin, begin + pc));
                begin += pc;
            }
        }

        void WorkerPool::start() noexcept {
            std::lock_guard lock(_mtx);
            if (_active) {
                return;
            }

            if (_wakeup_fd == -1) {
                _logger->error("WorkerPool wakeup descriptor is not initialized");
                return;
            }

            // После предыдущей остановки часть потоков могла выйти до чтения своего токена.
            std::uint64_t value = 0;
            while (true) {
                const ssize_t bytes = ::read(_wakeup_fd, &value, sizeof(value));
                if (bytes == sizeof(value)) continue;
                if (bytes == -1 && errno == EINTR) continue;
                if (bytes == -1 && errno == EAGAIN) break;

                _logger->error("read(wakeup_fd): {}", std::strerror(errno));
                return;
            }

            for (size_t i = 0; i < _config.thread_amount; ++i) {
                if (_loops[i]->reset(_wakeup_fd) == -1) {
                    _logger->error("Error prepare EventLoop {}", i);
                    return;
                }
            }

            _active = true;
            for (size_t i = 0; i < _config.thread_amount; ++i) {
                _threads.emplace_back(&EventLoop::run, _loops[i].get());
            }
            _logger->debug("Pool started with {} threads", _config.thread_amount);
        }

        void WorkerPool::stop() noexcept {
            {
                std::lock_guard lock(_mtx);
                if (!_active && _threads.empty()) {
                    return;
                }
                _active = false;

                for (auto& loop : _loops) {
                    loop->request_stop();
                }
            }

            // Семафорный eventfd выдаёт каждому заблокированному EventLoop ровно один токен.
            if (!_threads.empty() && _wakeup_fd != -1) {
                const std::uint64_t wakeup_count = _threads.size();
                ssize_t bytes = 0;
                do {
                    bytes = ::write(_wakeup_fd, &wakeup_count, sizeof(wakeup_count));
                } while (bytes == -1 && errno == EINTR);

                if (bytes == -1 && errno != EAGAIN) {
                    _logger->error("write(wakeup_fd): {}", std::strerror(errno));
                }
            }

            for (auto &el: _threads) {
                if (el.joinable()) { el.join(); }
            }

            _threads.clear();
            _logger->debug("Pool stoped");
        }

        WorkerPool::~WorkerPool() noexcept {
            stop();
            if (_wakeup_fd != -1) close(_wakeup_fd);
        }
    }
}
