#pragma once

#include <condition_variable>
#include <cstddef>
#include <functional>
#include <memory>
#include <mutex>
#include <queue>
#include <thread>
#include <vector>

#include "core/logger.hpp"

namespace TuWeb {
    namespace Core {
        /**
         * @brief Простой пул потоков для выполнения задач.
         */
        class ThreadPool
        {
        public:
            struct TPConfig {
                size_t thread_amount;
                Core::LogLevel log;
            };

            constexpr static TPConfig DefaultTPConfig {
                .thread_amount = 0,
                .log = Core::LogLevel::Info
            };

        private:
            /**
             * @brief Рабочий цикл одного потока пула.
             */
            void worker();

            TPConfig _config;
            
            std::vector<std::thread> _threads;
            std::queue<std::function<void()>> _tasks;
            bool _active;

            std::condition_variable _cv;
            std::mutex _mtx;

            std::unique_ptr<ITLogger> _logger;

        public:
            /**
             * @brief Создать пул потоков.
             * @param cap Количество потоков/ёмкость пула.
             */
            ThreadPool(TPConfig cfg = DefaultTPConfig) noexcept;

            /**
             * @brief Получить количество рабочих потоков.
             * @return Размер пула.
             */
            size_t size() const noexcept;

            /**
             * @brief Запустить рабочие потоки.
             */
            void start() noexcept;
            /**
             * @brief Добавить задачу в очередь.
             * @param task Задача для выполнения.
             */
            void add_task(std::function<void()> task) noexcept;
            /**
             * @brief Остановить обработку задач после выполнения уже взятых задач.
             */
            void stop() noexcept;

            /**
             * @brief Остановить пул и освободить ресурсы.
             */
            ~ThreadPool() noexcept;
        };
    }
}
