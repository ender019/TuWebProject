#pragma once

#include "http/router.hpp"
#include <vector>

namespace TuWeb {

    class Server
    {
    private:
        int _epoll_fd;
        int _listen_fd;

        int _port;

        Http::Router _router;

        // Состояние обработки клиентского соединения
        enum class State {
            READING,   // читаем запрос
            WRITING,   // отправляем ответ
            CLOSING    // соединение будет закрыто после завершения операций
        };

        // Контекст одного соединения
        struct Connection {
            int fd;
            State state = State::READING;
            std::vector<char> read_buffer;   // кольцевой буфер не нужен, просто добавляем в конец
            std::vector<char> write_buffer;  // сюда кладём ответ
            size_t write_offset = 0;         // сколько байт уже отправлено из write_buffer

            explicit Connection(int client_fd);
        };

        // Удаление клиента из epoll, закрытие сокета и освобождение памяти
        void close_connection(Connection* conn);
        void process(Server::Connection *conn, size_t request_size);

        void cwrite(Connection *conn);
        int cread(Connection *conn);

    public:
        Server(int port);

        int run();
        Http::Router& setup_routing();

        ~Server();
    };
}
