#pragma once

#include <string>
#include <string_view>
#include <variant>

#include "http/http.hpp"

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
            Parser(Parser& obj) = delete;

            /**
             * @brief Проверить, содержит ли буфер полный HTTP-запрос.
             * @param str Буфер чтения; при успехе сужается до одного полного запроса.
             * @return 1 если запрос готов, 0 если нужно дочитать данные, -1 если запрос некорректен.
             */
            int check(std::string_view buf) const noexcept;
            /**
             * @brief Разобрать полный HTTP-запрос.
             * @param buf Сырые байты входного HTTP-запроса.
             * @return Request при успехе или текст ошибки при некорректном/неполном запросе.
             */
            std::variant<Request, std::string> parse(std::string_view buf) const noexcept;
            std::string build(Http::Response resp) const noexcept;
            std::string error(std::string&& err) const noexcept;
        };
    }
}
