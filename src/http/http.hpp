#pragma once

#include <map>
#include <string>
#include <unordered_map>
#include <string_view>

namespace TuWeb {
    namespace Http {
        /**
         * @brief HTTP-метод запроса.
         */
        enum class Method {
            GET,
            POST,
            PUT,
            DELETE,
            HEAD,
            OPTIONS,
            PATCH,
            CONNECT,
            TRACE,
            Unknown  // на случай нераспознанного метода
        };

        /**
         * @brief Статус обработки запроса/соединения.
         */
        enum class StatusCode {
            OK = 200,
            Created = 201,
            NoContent = 204,
            MovedPermanently = 301,
            BadRequest = 400,
            Unauthorized = 401,
            Forbidden = 403,
            NotFound = 404,
            MethodNotAllowed = 405,
            InternalServerError = 500,
            NotImplemented = 501,
            BadGateway = 502,
            ServiceUnavailable = 503
        };

        /**
         * @brief HTTP-контекст запроса и ответа.
         */
        class Context
        {
        private:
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
           
        public:
            /**
             * @brief Разобрать входящий HTTP-запрос.
             */
            Context(std::string bites);

            /**
             * @brief Получить HTTP-метод запроса.
             */
            Method get_method() const;
            /**
             * @brief Получить путь запроса без query-строки.
             */
            std::string_view get_path() const;
            /**
             * @brief Получить тело входящего HTTP-запроса.
             */
            std::string_view get_payload() const;
            /**
             * @brief Получить значение заголовка по имени.
             */
            std::string_view get_header(const std::string& key) const;
            /**
             * @brief Получить query-параметр по имени.
             */
            std::string_view get_query(const std::string& key) const;
            /**
             * @brief Получить path-параметр по имени.
             */
            std::string_view get_param(const std::string& key) const;
            /**
             * @brief Добавить пустой path-параметр.
             */
            void set_param(std::string key, std::string value);

            /**
             * @brief Установить HTTP-статус ответа.
             */
            void set_status(StatusCode status);
            /**
             * @brief Установить заголовок ответа.
             */
            void set_header(std::string key, std::string value);
            /**
             * @brief Установить тело HTTP-ответа.
             */
            void set_body(std::string body);
            /**
             * @brief Сериализовать ответ в HTTP-байты.
             */
            std::string response_to_bites() const;
        };

    } // namespace Core
} // namespace TuWeb
