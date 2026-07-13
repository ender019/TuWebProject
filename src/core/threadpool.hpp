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
        private:
            /**
             * @brief Рабочий цикл одного потока пула.
             */
            void worker();
            
            std::vector<std::thread> _threads;
            std::queue<std::function<void()>> _tasks;
            size_t _cap;
            bool _active;

            std::condition_variable _cv;
            std::mutex _mtx;

            std::unique_ptr<ITLogger> _logger;

        public:
            /**
             * @brief Создать пул потоков.
             * @param cap Количество потоков/ёмкость пула.
             */
            ThreadPool(size_t cap = 0) noexcept;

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
