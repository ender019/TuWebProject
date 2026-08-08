#pragma once

#include <cstddef>
#include <memory>
#include <sys/epoll.h>
#include <vector>

#include "core/conn_manager.hpp"
#include "core/logger.hpp"

namespace TuWeb {
    namespace Core {
        /**
         * @brief Принимает клиентские соединения и обрабатывает сигнал остановки.
         */
        class Listner
        {
        private:
            static constexpr std::size_t MaxEvents = 1024;

            int _listen_fd;
            int _conn_fd;
            int _epoll_fd;
            int _signal_fd;

            int _ready;
            std::vector<epoll_event> _events;
            std::vector<int> _conns;

            ConnectionManager* _cmgr;
            std::unique_ptr<ITLogger> _logger;

        public:
            /**
             * @brief Создать TCP-слушатель на указанном порту.
             * @param port TCP-порт для прослушивания.
             * @param cmgr Менеджер принятых соединений.
             */
            explicit Listner(int port, ConnectionManager* cmgr) noexcept;
            Listner(const Listner &obj) = delete;
            Listner& operator=(const Listner &obj) = delete;

            /**
             * @brief Подключить signalfd к циклу ожидания слушателя.
             * @param signal_fd Дескриптор заблокированных сигналов остановки.
             * @return 1 при успехе, -1 при ошибке.
             */
            int set_interrupt(int signal_fd) noexcept;
            /**
             * @brief Ожидать новые соединения, SIGINT или SIGTERM.
             * @return 1 после сетевого события, 0 после сигнала остановки, -1 при ошибке.
             */
            int wait() noexcept;
            /** @brief Извлечь принятые клиентские дескрипторы. */
            std::vector<int> get() noexcept;

            /** @brief Закрыть слушающий сокет и внутренний epoll. */
            ~Listner();
        };
    }
}
