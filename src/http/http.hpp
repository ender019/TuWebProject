#pragma once

#include <map>
#include <string>
#include <unordered_map>
#include <string_view>

namespace TuWeb {
    namespace Http {
        struct Method {
            static constexpr std::string_view GET = "GET";
            static constexpr std::string_view POST = "POST";
            static constexpr std::string_view PUT = "PUT";
            static constexpr std::string_view DELETE = "DELETE";
            static constexpr std::string_view HEAD = "HEAD";
            static constexpr std::string_view OPTIONS = "OPTIONS";
            static constexpr std::string_view PATCH = "PATCH";
            static constexpr std::string_view CONNECT = "CONNECT";
            static constexpr std::string_view TRACE = "TRACE";
            static constexpr std::string_view Unknown = "Unknown";  // на случай нераспознанного метода
        };

        // Статус обработки запроса/соединения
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

        // Входящий HTTP-запрос
        class Request {
        public:
            std::string _method;
            std::string _path;
            std::string _version;
            std::map<std::string, std::string> _queries;
            std::map<std::string, std::string> _params;
            std::unordered_map<std::string, std::string> _headers;
            std::string _body;  // полезная нагрузка (POST/PUT)

            // Получить значение заголовка по имени (безопасно, возвращает пустой view)
            std::string_view get_header(const std::string& key) const;
            std::string_view get_query(const std::string& key) const;
            std::string_view get_param(const std::string& key) const;

            static Request from_bites(std::string bites);
        };

        // Исходящий HTTP-ответ
        class Response {
        private:
            std::string _version = "HTTP/1.1";
            StatusCode _status_code = StatusCode::OK;
            std::unordered_map<std::string, std::string> _headers;
            std::string _body;

        public:
            Response() = default;
            Response(StatusCode code, std::string body = "");

            void set_status(StatusCode status);
            void set_header(std::string key, std::string value);
            std::string to_bites() const;
        };

    } // namespace Core
} // namespace TuWeb
