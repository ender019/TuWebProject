#pragma once

#include "core/logger.hpp"
#include "core/threadpool.hpp"
#include "core/listner.hpp"
#include "core/connection.hpp"
#include "http/parser.hpp"
#include "http/router.hpp"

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
            Core::LogLevel log;
            Core::ThreadPool::TPConfig thread_config;
        };

        constexpr static SConfig DefaultSConfig {
            .host = "0.0.0.0",
            .port = 8080,
            .log = Core::LogLevel::Info,
            .thread_config = Core::ThreadPool::DefaultTPConfig
        };

    private:
        int _epoll_fd;
        int _listen_fd;

        SConfig _config;

        std::unique_ptr<Core::ITLogger> _logger;
        Core::Listner _listner;
        Core::ThreadPool _tp;
        Http::Router _router;
        Http::Parser _parser;

        /**
         * @brief Обработать полностью прочитанный HTTP-запрос.
         * @param conn Контекст соединения.
         * @param request_size Размер полного запроса в буфере чтения.
         */
        void process(Core::Connection *conn);

    public:
        /**
         * @brief Создать сервер на заданном порту.
         * @param port TCP-порт для прослушивания.
         */
        Server(SConfig config = DefaultSConfig);

        /**
         * @brief Запустить цикл обработки событий.
         * @return 0 при штатном завершении, иначе код ошибки.
         */
        int run();
        /**
         * @brief Получить маршрутизатор для регистрации маршрутов.
         * @return Ссылка на внутренний маршрутизатор сервера.
         */
        Http::Router& setup_routing();

        /**
         * @brief Остановить сервер и закрыть системные дескрипторы.
         */
        ~Server();
    };
}
