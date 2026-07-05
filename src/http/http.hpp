#pragma once

#include "core/socket.hpp"
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <string_view>

namespace TuWeb {
    namespace Http {
        /**
         * @brief Supported HTTP protocol versions.
         *
         * This enumeration represents the HTTP protocol version used by
         * requests and responses.
         */
        enum class Version {
            HTTP_1_0, // HTTP/1.0
            HTTP_1_1, // HTTP/1.1
            HTTP_2_0  // HTTP/2.0
        };

        /**
         * @brief HTTP-метод запроса.
         */
        enum class Method {
            GET,      ///< Метод GET.
            POST,     ///< Метод POST.
            PUT,      ///< Метод PUT.
            DELETE,   ///< Метод DELETE.
            HEAD,     ///< Метод HEAD.
            OPTIONS,  ///< Метод OPTIONS.
            PATCH,    ///< Метод PATCH.
            CONNECT,  ///< Метод CONNECT.
            TRACE,    ///< Метод TRACE.
            Unknown   ///< Нераспознанный HTTP-метод.
        };

        /**
         * @brief Статус обработки запроса/соединения.
         */
        enum class StatusCode {
            OK = 200,                    ///< Запрос успешно обработан.
            Created = 201,               ///< Ресурс создан.
            NoContent = 204,             ///< Успешно, без тела ответа.
            MovedPermanently = 301,      ///< Ресурс перемещён на постоянный адрес.
            BadRequest = 400,            ///< Некорректный запрос.
            Unauthorized = 401,          ///< Требуется авторизация.
            Forbidden = 403,             ///< Доступ запрещён.
            NotFound = 404,              ///< Ресурс не найден.
            MethodNotAllowed = 405,      ///< Метод не разрешён для маршрута.
            InternalServerError = 500,   ///< Внутренняя ошибка сервера.
            NotImplemented = 501,        ///< Возможность не реализована.
            BadGateway = 502,            ///< Ошибка шлюза.
            ServiceUnavailable = 503     ///< Сервис временно недоступен.
        };

        /**
         * @brief HTTP-контекст запроса и ответа.
         */
        class Context
        {
        private:
            Core::LinkSocket* socket;

            Method _method = Method::Unknown;
            std::string _path;
            std::string _version;
            std::map<std::string, std::string> _queries;
            std::map<std::string, std::string> _params;
            std::unordered_map<std::string, std::string> _headers;
            std::unordered_map<std::string, std::string> _response_headers;
            std::string _payload;  // полезная нагрузка (POST/PUT)
            // Response
            StatusCode _status_code = StatusCode::OK;
            std::string _body;  // полезная нагрузка (POST/PUT)

            std::optional<std::string> _error;
           
        public:
            /**
             * @brief Проверить, содержит ли буфер полный HTTP-запрос.
             * @param str Буфер чтения; при успехе сужается до одного полного запроса.
             * @return 1 если запрос готов, 0 если нужно дочитать данные, -1 если запрос некорректен.
             */
            static int check_valid(std::string_view& str) noexcept;

            /**
             * @brief Разобрать входящий HTTP-запрос.
             * @param bites Сырые байты HTTP-запроса.
             * @throws std::invalid_argument Если запрос имеет некорректный формат.
             */
            Context(Core::LinkSocket* socket) noexcept;

            /**
             * @brief Получить HTTP-метод запроса.
             * @return Метод запроса или Method::Unknown.
             */
            Method get_method() const noexcept;
            /**
             * @brief Получить путь запроса без query-строки.
             * @return Путь запроса.
             */
            std::string_view get_path() const noexcept;
            /**
             * @brief Получить тело входящего HTTP-запроса.
             * @return Тело запроса.
             */
            std::string_view get_payload() const noexcept;
            /**
             * @brief Получить значение заголовка по имени.
             * @param key Имя заголовка.
             * @return Значение заголовка или пустой view, если заголовок не найден.
             */
            std::string_view get_header(const std::string& key) const;
            /**
             * @brief Получить query-параметр по имени.
             * @param key Имя query-параметра.
             * @return Значение параметра или пустой view.
             */
            std::string_view get_query(const std::string& key) const;
            /**
             * @brief Получить path-параметр по имени.
             * @param key Имя path-параметра.
             * @return Значение параметра или пустой view.
             */
            std::string_view get_param(const std::string& key) const;
            /**
             * @brief Установить path-параметр.
             * @param key Имя параметра.
             * @param value Значение параметра.
             */
            void set_param(std::string key, std::string value) noexcept;

            /**
             * @brief Установить HTTP-статус ответа.
             * @param status Статус ответа.
             */
            void set_status(StatusCode status) noexcept;
            /**
             * @brief Установить заголовок ответа.
             * @param key Имя заголовка.
             * @param value Значение заголовка.
             */
            void set_header(std::string key, std::string value) noexcept;
            /**
             * @brief Установить тело HTTP-ответа.
             * @param body Тело ответа.
             */
            void set_body(std::string body);
            /**
             * @brief Сериализовать ответ в HTTP-байты.
             * @return Сырые байты HTTP-ответа.
             */
            std::string response_to_bites() const;

            /**
             * @brief Проверить, была ли ошибка при разборе запроса.
             * @return true, если контекст содержит ошибку парсинга.
             */
            bool has_error() const noexcept;
            /**
             * @brief Получить текст ошибки парсинга.
             * @return Текст ошибки или пустая строка, если ошибки нет.
             */
            std::string_view error() const noexcept;
        };

    } // namespace Core
} // namespace TuWeb
