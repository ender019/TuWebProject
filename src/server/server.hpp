#pragma once

#include "core/threadpool.hpp"
#include "http/router.hpp"
#include <cstddef>
#include <vector>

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

        Http::Router _router;
        Core::ThreadPool _tp;

        /**
         * @brief Состояние обработки клиентского соединения.
         */
        enum class State {
            READING,   // читаем запрос
            WRITING,   // отправляем ответ
            CLOSING    // соединение будет закрыто после завершения операций
        };

        /**
         * @brief Контекст одного клиентского соединения.
         */
        struct Connection {
            int fd;
            State state = State::READING;
            std::vector<char> read_buffer;   // кольцевой буфер не нужен, просто добавляем в конец
            std::vector<char> write_buffer;  // сюда кладём ответ
            size_t write_offset = 0;         // сколько байт уже отправлено из write_buffer

            /**
             * @brief Создать контекст соединения.
             * @param client_fd Файловый дескриптор клиентского сокета.
             */
            explicit Connection(int client_fd);
        };

        /**
         * @brief Удалить клиента из epoll, закрыть сокет и освободить контекст.
         * @param conn Контекст соединения.
         */
        void close_connection(Connection* conn);
        /**
         * @brief Обработать полностью прочитанный HTTP-запрос.
         * @param conn Контекст соединения.
         * @param request_size Размер полного запроса в буфере чтения.
         */
        void process(Server::Connection *conn, size_t request_size);

        /**
         * @brief Отправить накопленный ответ клиенту.
         * @param conn Контекст соединения.
         */
        void cwrite(Connection *conn);
        /**
         * @brief Прочитать доступные данные из клиентского сокета.
         * @param conn Контекст соединения.
         * @return 0, если соединение остаётся открытым; иначе 1.
         */
        int cread(Connection *conn);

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
