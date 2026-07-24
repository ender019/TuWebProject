#pragma once

#include <any>
#include <cstddef>
#include <string>

#include "utils/ring_buffer.hpp"

namespace TuWeb {
    namespace Core {

        /**
         * @brief Владеет сокетом, его буферами и контекстом обработки.
         */
        class Connection
        {
        public:
            /**
             * @brief Состояние соединения в цикле обработки событий.
             */
            enum class Status {
                WAIT,
                READ,
                PROCESS,
                WRITE,
                ERROR,
                CLOSE,
            };


        private:
            int _epol_fd;

            int _fd;
            Status _status;

            Utils::RingBuffer _ibuffer;
            Utils::RingBuffer _obuffer;

            bool _keep_alive;
            std::any _context;

        public:
            /**
             * @brief Создать соединение, владеющее файловым дескриптором.
             * @param fd Файловый дескриптор сокета.
             */
            explicit Connection(int fd) noexcept;
            Connection(const Connection &obj) = delete;
            Connection& operator=(const Connection &obj) = delete;

            /** @brief Получить файловый дескриптор сокета. */
            int get_fd() const noexcept;
            /** @brief Получить текущее состояние соединения. */
            Status status() const noexcept;
            /** @brief Изменить состояние соединения. */
            int set_status(Status status) noexcept;
            bool keep_alive() const noexcept;
            void set_keep_alive(const bool val) noexcept;

            /** @brief Прочитать доступные байты из сокета во входной буфер. */
            int read() noexcept;
            /** @brief Записать накопленный выходной буфер в сокет. */
            int write() noexcept;

            /** @brief Получить копию непрочитанных входных байтов. */
            std::string get_input() const noexcept;
            /**
             * @brief Удалить обработанные байты из начала входного буфера.
             * @param size Количество обработанных байтов.
             * @return true, если байты удалены.
             */
            int consume_input(std::size_t size) noexcept;
            /** @brief Добавить сериализованный ответ в выходной буфер. */
            void set_output(std::string&& buf) noexcept;

            /** @brief Получить изменяемый контекст обработки соединения. */
            std::any& get_context() noexcept;
            /** @brief Заменить контекст обработки соединения. */
            void update_context(std::any context);

            /** @brief Закрыть принадлежащий соединению сокет. */
            ~Connection();
        };
    }
}
