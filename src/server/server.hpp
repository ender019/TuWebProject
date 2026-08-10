#pragma once

#include "core/conn_manager.hpp"
#include "core/logger.hpp"
#include "core/threadpool.hpp"
#include "core/listner.hpp"
#include "core/connection.hpp"
#include "http/parser.hpp"
#include "http/router.hpp"

#include <signal.h>

namespace TuWeb {

    /**
     * @brief Неблокирующий HTTP-сервер на epoll.
     */
    class Server
    {
    public:
        struct SConfig {
            std::string_view host;
            int port;
            size_t connection_limit;
            Core::LogLevel log;
            Core::WorkerPool::WPConfig thread_config;
        };

        constexpr static SConfig DefaultSConfig{
            "0.0.0.0",
            8080,
            1024,
            Core::LogLevel::Info,
            Core::WorkerPool::DefaultWPConfig
        };

    private:
        int _epoll_fd;
        int _listen_fd;
        int _signal_fd;
        sigset_t _signal_mask;
        sigset_t _previous_signal_mask;
        bool _signal_mask_set;

        SConfig _config;

        Core::ConnectionManager _cmgr;
        Core::Listner _listner;
        Core::WorkerPool _tp;
        Http::Router _router;
        Http::Parser _parser;
        std::unique_ptr<Core::ITLogger> _logger;

        int process(Core::Connection *conn) const noexcept;

    public:
        /**
         * @brief Создать сервер с указанной конфигурацией.
         * @param config Настройки сервера.
         */
        Server(SConfig config = DefaultSConfig) noexcept;

        /**
         * @brief Запустить цикл обработки событий.
         * @return 0 при штатном завершении, иначе код ошибки.
         */
        int run() noexcept;
        /**
         * @brief Получить маршрутизатор для регистрации маршрутов.
         * @return Ссылка на внутренний маршрутизатор сервера.
         */
        Http::Router& setup_routing() noexcept;

        /**
         * @brief Остановить сервер и закрыть системные дескрипторы.
         */
        ~Server() noexcept;
    };
}
