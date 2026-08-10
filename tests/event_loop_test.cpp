#include "core/event_loop.hpp"
#include "core/threadpool.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <cstdint>
#include <sys/eventfd.h>
#include <thread>
#include <unistd.h>

TEST(EventLoop, StopWakesBlockedRun) {
    TuWeb::Core::ConnectionManager connection_manager;
    TuWeb::Core::EventLoop event_loop([](TuWeb::Core::Connection*) {
        return 1;
    }, &connection_manager);
    const int wakeup_fd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC | EFD_SEMAPHORE);

    ASSERT_NE(wakeup_fd, -1);
    ASSERT_EQ(event_loop.reset(wakeup_fd), 1);

    std::thread worker([&event_loop] {
        event_loop.run();
    });

    // Даём рабочему потоку войти в epoll_wait перед отправкой wakeup-сигнала.
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    event_loop.request_stop();
    const std::uint64_t signal = 1;
    EXPECT_EQ(::write(wakeup_fd, &signal, sizeof(signal)), static_cast<ssize_t>(sizeof(signal)));
    worker.join();
    close(wakeup_fd);

    SUCCEED();
}

TEST(EventLoop, StopBeforeRunPreventsBlocking) {
    TuWeb::Core::ConnectionManager connection_manager;
    TuWeb::Core::EventLoop event_loop([](TuWeb::Core::Connection*) {
        return 1;
    }, &connection_manager);
    const int wakeup_fd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC | EFD_SEMAPHORE);

    ASSERT_NE(wakeup_fd, -1);
    ASSERT_EQ(event_loop.reset(wakeup_fd), 1);
    event_loop.request_stop();
    event_loop.run();
    close(wakeup_fd);

    SUCCEED();
}

TEST(WorkerPool, StopWakesEveryEventLoop) {
    TuWeb::Core::ConnectionManager connection_manager;
    const TuWeb::Core::WorkerPool::WPConfig config{
        2,
        TuWeb::Core::LogLevel::Error
    };
    TuWeb::Core::WorkerPool worker_pool(
        [](TuWeb::Core::Connection*) {
            return 1;
        },
        &connection_manager,
        config
    );

    worker_pool.start();
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    worker_pool.stop();
    worker_pool.start();
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    worker_pool.stop();

    SUCCEED();
}
