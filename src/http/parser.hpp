#pragma once

#include <string>
#include <string_view>
#include <variant>

#include "http/http.hpp"

namespace TuWeb {
    namespace Http {
        class Parser
        {
        public:
            Parser() = default;
            Parser(Parser& obj) = delete;

            /**
             * @brief Проверить, содержит ли буфер полный HTTP-запрос.
             * @param str Буфер чтения; при успехе сужается до одного полного запроса.
             * @return 1 если запрос готов, 0 если нужно дочитать данные, -1 если запрос некорректен.
             */
            int check(std::string_view buf) noexcept;
            std::variant<Request, std::string> parse(std::string_view buf) noexcept;
        };
    }
}
