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
             * @param bites Сырые байты HTTP-запроса.
             * @throws std::invalid_argument Если запрос имеет некорректный формат.
             */
            Context(std::string bites);

            /**
             * @brief Получить HTTP-метод запроса.
             * @return Метод запроса или Method::Unknown.
             */
            Method get_method() const;
            /**
             * @brief Получить путь запроса без query-строки.
             * @return Путь запроса.
             */
            std::string_view get_path() const;
            /**
             * @brief Получить тело входящего HTTP-запроса.
             * @return Тело запроса.
             */
            std::string_view get_payload() const;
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
            void set_param(std::string key, std::string value);

            /**
             * @brief Установить HTTP-статус ответа.
             * @param status Статус ответа.
             */
            void set_status(StatusCode status);
            /**
             * @brief Установить заголовок ответа.
             * @param key Имя заголовка.
             * @param value Значение заголовка.
             */
            void set_header(std::string key, std::string value);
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
        };

    } // namespace Core
} // namespace TuWeb
