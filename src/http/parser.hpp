#pragma once

#include <optional>
#include <string>

#include "http/context.hpp"
#include "core/connection.hpp"

namespace TuWeb {
    namespace Http {
        /**
         * @brief Парсер HTTP-запросов из сырого входного буфера.
         */
        class Parser
        {
        public:
            /**
             * @brief Создать парсер HTTP-запросов.
             */
            Parser() = default;
            /**
             * @brief Запретить копирование парсера.
             */
            Parser(const Parser& obj) = delete;
            Parser& operator=(const Parser& obj) = delete;

            /**
             * @brief Продолжить последовательный разбор HTTP-запроса.
             * @param conn Соединение с входным буфером и состоянием запроса.
             * @return Текст ошибки либо std::nullopt, если данных пока недостаточно или запрос готов.
             */
            std::optional<std::string> parse(Core::Connection *conn) const noexcept;

            /**
             * @brief Извлечь контекст полностью разобранного запроса.
             * @param conn Соединение с состоянием запроса.
             * @return Готовый контекст либо std::nullopt, если разбор ещё не завершён.
             */
            std::optional<Context> get_context(Core::Connection *conn) const noexcept;

            /**
             * @brief Сериализовать ответ контекста в выходной буфер соединения.
             * @param conn Соединение для отправки ответа.
             * @param ctx Обработанный HTTP-контекст.
             */
            void build(Core::Connection *conn, Context &ctx) const noexcept;

            /**
             * @brief Записать ответ 400 Bad Request в соединение.
             * @param conn Соединение для отправки ответа.
             * @param err Текст ошибки разбора.
             */
            void error(Core::Connection *conn, std::string &&err) const noexcept;
        };
    }
}
