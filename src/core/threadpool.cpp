#include "core/threadpool.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <memory>
#include <mutex>
#include <iostream>
#include <thread>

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
            std::cout << "Result threads amount is " << _config.thread_amount << std::endl;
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
            _logger->info("Pool started with {} threads", _config.thread_amount);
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
            _logger->info("Pool started");
        }

        ThreadPool::~ThreadPool() noexcept {
            stop();
        }
    }
}
