#pragma once

#include <cstddef>
#include <map>
#include <string>
#include <unordered_map>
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
         * @brief Текущий этап последовательного разбора HTTP-запроса.
         */
        enum class ParseStatus {
            Method,  ///< Ожидается HTTP-метод.
            Path,    ///< Ожидается target запроса.
            Version, ///< Ожидается версия HTTP.
            Headers, ///< Ожидаются заголовки.
            Body,    ///< Ожидается тело запроса.
            Ready,   ///< Запрос полностью разобран.
        };

        /**
         * @brief Разобранный HTTP-запрос и состояние его построения.
         */
        struct Request {
            ParseStatus pstatus = ParseStatus::Method;
            Method method = Method::Unknown;
            std::string path;
            std::string version = "HTTP/1.1";
            std::map<std::string, std::string> queries;
            std::map<std::string, std::string> params;
            std::unordered_map<std::string, std::string> headers;
            std::string body;  // полезная нагрузка (POST/PUT)
        };

        /**
         * @brief Данные HTTP-ответа перед сериализацией.
         */
        struct Response {
            StatusCode status;
            std::string version = "HTTP/1.1";
            std::unordered_map<std::string, std::string> headers;
            std::string body;  // полезная нагрузка (POST/PUT)
        };

    } // namespace Http
} // namespace TuWeb
