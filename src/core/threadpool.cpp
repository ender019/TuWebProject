#include "core/threadpool.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <mutex>
#include <iostream>
#include <thread>

namespace TuWeb {
    namespace Core {
        ////////////////////////////////////////////////////////////////////
        // ------------------------ ThreadPool --------------------------- //
        ////////////////////////////////////////////////////////////////////

        void ThreadPool::worker() {
            while (true) {
                std::function<void()> task;

                std::cout << "Wait task\n";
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

                std::cout << "Execute task\n";
                task();
            }
        }

        ThreadPool::ThreadPool(size_t cap) noexcept : _active(false)
        {
            size_t mx = std::thread::hardware_concurrency();
            if (cap == 0) {
                cap = mx;
            }
            _cap = std::min(cap, std::max<size_t>(mx, 1));
            std::cout << "Result threads amount is " << _cap << std::endl;
        }

        size_t ThreadPool::size() const noexcept {
            return _cap;
        }

        void ThreadPool::add_task(std::function<void()> task) noexcept {
            {
                std::lock_guard lock(_mtx);
                _tasks.push(std::move(task));
            }
            std::cout << "Task added" << std::endl;
            _cv.notify_one();
        }

        void ThreadPool::start() noexcept {
            std::lock_guard lock(_mtx);
            if (_active) {
                return;
            }

            _active = true;
            for (size_t i = 0; i < _cap; ++i) {
                _threads.emplace_back(&ThreadPool::worker, this);
            }
            std::cout << "Pool started" << std::endl;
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
            std::cout << "Pool stoped" << std::endl;
        }

        ThreadPool::~ThreadPool() noexcept {
            stop();
        }
    }
}
