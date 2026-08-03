
#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <sys/epoll.h>
#include <vector>

#include "core/conn_manager.hpp"
#include "core/connection.hpp"
#include "core/logger.hpp"

namespace TuWeb {
    namespace Core {
        class WorkerPool;

        /**
         * @brief Цикл обработки клиентских соединений на основе epoll.
         */
        class EventLoop
        {
        private:
            static constexpr std::size_t MaxEvents = 1024;

            enum class EpollMod: uint32_t {
                READ = EPOLLIN | EPOLLET | EPOLLRDHUP,
                WRITE = EPOLLOUT | EPOLLET | EPOLLRDHUP,
            };

            int _epoll_fd;
            int _wakeup_fd;
            std::vector<epoll_event> _events;
            std::vector<Connection*> _conns;
            std::atomic<size_t> _active_conns;
            std::atomic<bool> _stop_requested;

            std::function<int(Connection*)> _processor;
            ConnectionManager* _cmgr;
            std::unique_ptr<ITLogger> _logger;

            void close_connection(Connection* conn) noexcept;
            int wait() noexcept;
            int set_mod(Connection* conn, EpollMod mod) noexcept;
            void reset() noexcept;

            friend class WorkerPool;

        public:
            /**
             * @brief Создать цикл событий с обработчиком готового соединения.
             * @param processor Обработчик HTTP-соединения.
             */
            explicit EventLoop(std::function<int(Connection*)> processor, ConnectionManager* cmgr) noexcept;
            EventLoop(const EventLoop &obj) = delete;
            EventLoop& operator=(const EventLoop &obj) = delete;

            /** @brief Получить количество активных соединений. */
            size_t active_connections() const noexcept;
            /** @brief Добавить принятые файловые дескрипторы в epoll. */
            void add(std::vector<int> fds) noexcept;
            /** @brief Запустить цикл ожидания и обработки событий. */
            void run() noexcept;
            /** @brief Остановить цикл и разбудить заблокированный epoll_wait. */
            void stop() noexcept;

            /** @brief Остановить цикл и освободить системные дескрипторы. */
            ~EventLoop();
        };
    }
}
