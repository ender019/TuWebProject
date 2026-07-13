#pragma once

#include "core/logger.hpp"
#include "core/threadpool.hpp"
#include "core/consumer.hpp"
#include "core/socket.hpp"
#include "http/parser.hpp"
#include "http/router.hpp"

namespace TuWeb {

    /**
     * @brief Неблокирующий HTTP-сервер на epoll.
     */
    class Server
    {
    private:
        int _epoll_fd;
        int _listen_fd;

        int _port;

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
        Server(int port);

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
