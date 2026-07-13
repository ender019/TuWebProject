#pragma once

#include "core/logger.hpp"
#include "core/threadpool.hpp"
#include "core/consumer.hpp"
#include "core/socket.hpp"
#include "http/parser.hpp"
#include "http/router.hpp"
#include "server/config.hpp"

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

        HttpServer::SConfig _config;

        std::unique_ptr<Core::ITLogger> _logger;
        Core::Consumer _consumer;
        Core::ThreadPool _tp;
        Http::Router _router;
        Http::Parser _parser;

        /**
         * @brief Обработать полностью прочитанный HTTP-запрос.
         * @param conn Контекст соединения.
         * @param request_size Размер полного запроса в буфере чтения.
         */
        void process(Core::LinkSocket *conn);

    public:
        /**
         * @brief Создать сервер на заданном порту.
         * @param port TCP-порт для прослушивания.
         */
        Server(HttpServer::SConfig config = HttpServer::DefaultSConfig);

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
