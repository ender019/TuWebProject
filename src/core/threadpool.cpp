#include "core/threadpool.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <memory>
#include <mutex>
#include <thread>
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
            _config(cfg), _active(false),
            _logger(std::make_unique<Utils::CliTLogger>("WorkerPool", cfg.log))
        {
            size_t cap = cfg.thread_amount;
            size_t mx = std::thread::hardware_concurrency();
            if (cap == 0) {
                cap = mx;
            }
            _config.thread_amount = std::min(cap, std::max<size_t>(mx, 1));
            _logger->trace("Result threads amount is {}", _config.thread_amount);
            for (size_t i = 0; i < _config.thread_amount; ++i) _loops.push_back(std::make_unique<EventLoop>(_prc, cmgr));
        }

        size_t WorkerPool::size() const noexcept {
            return _config.thread_amount;
        }

        void WorkerPool::push(std::vector<int> idx) noexcept {
            if (idx.empty()) return;
            std::vector<size_t> load(_config.thread_amount);
            size_t el = 0;
            for (size_t i = 0; i < _config.thread_amount; ++i) {
                load[i] = _loops[i]->active_connections();
                if (load[el] > load[i]) el = i;
            }
            _loops[el]->add(idx);
        }

        void WorkerPool::start() noexcept {
            std::lock_guard lock(_mtx);
            if (_active) {
                return;
            }

            _active = true;
            for (auto& loop : _loops) {
                loop->reset();
            }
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
            }

            // Каждый eventfd будит соответствующий поток, заблокированный в epoll_wait.
            for (auto& loop : _loops) {
                loop->stop();
            }

            for (auto &el: _threads) {
                if (el.joinable()) { el.join(); }
            }

            _threads.clear();
            _logger->debug("Pool stoped");
        }

        WorkerPool::~WorkerPool() noexcept {
            stop();
        }
    }
}
