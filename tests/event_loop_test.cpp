#include "core/event_loop.hpp"
#include "core/threadpool.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <thread>

TEST(EventLoop, StopWakesBlockedRun) {
    TuWeb::Core::EventLoop event_loop([](TuWeb::Core::Connection*) {
        return 1;
    });

    std::thread worker([&event_loop] {
        event_loop.run();
    });

    // Даём рабочему потоку войти в epoll_wait перед отправкой wakeup-сигнала.
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    event_loop.stop();
    worker.join();

    SUCCEED();
}

TEST(EventLoop, StopBeforeRunPreventsBlocking) {
    TuWeb::Core::EventLoop event_loop([](TuWeb::Core::Connection*) {
        return 1;
    });

    event_loop.stop();
    event_loop.run();

    SUCCEED();
}

TEST(WorkerPool, StopWakesEveryEventLoop) {
    const TuWeb::Core::WorkerPool::WPConfig config{
        2,
        TuWeb::Core::LogLevel::Error
    };
    TuWeb::Core::WorkerPool worker_pool(
        [](TuWeb::Core::Connection*) {
            return 1;
        },
        config
    );

    worker_pool.start();
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    worker_pool.stop();

    SUCCEED();
}
