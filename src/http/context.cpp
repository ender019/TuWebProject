#include "http/context.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>
#include <string_view>
#include <utility>

namespace TuWeb {
    namespace Http {
        namespace {
            bool same_header_name(std::string_view left, std::string_view right) {
                if (left.size() != right.size()) {
                    return false;
                }

                return std::equal(left.begin(), left.end(), right.begin(), [](char a, char b) {
                    return std::tolower(static_cast<unsigned char>(a)) ==
                           std::tolower(static_cast<unsigned char>(b));
                });
            }

            bool has_header(const std::unordered_map<std::string, std::string>& headers,
                            std::string_view key) {
                return std::any_of(headers.begin(), headers.end(), [key](const auto& header) {
                    return same_header_name(header.first, key);
                });
            }

            std::string_view reason_phrase(StatusCode code) {
                switch (code) {
                    case StatusCode::OK:
                        return "OK";
                    case StatusCode::Created:
                        return "Created";
                    case StatusCode::NoContent:
                        return "No Content";
                    case StatusCode::MovedPermanently:
                        return "Moved Permanently";
                    case StatusCode::BadRequest:
                        return "Bad Request";
                    case StatusCode::Unauthorized:
                        return "Unauthorized";
                    case StatusCode::Forbidden:
                        return "Forbidden";
                    case StatusCode::NotFound:
                        return "Not Found";
                    case StatusCode::MethodNotAllowed:
                        return "Method Not Allowed";
                    case StatusCode::InternalServerError:
                        return "Internal Server Error";
                    case StatusCode::NotImplemented:
                        return "Not Implemented";
                    case StatusCode::BadGateway:
                        return "Bad Gateway";
                    case StatusCode::ServiceUnavailable:
                        return "Service Unavailable";
                }

                return "Unknown";
            }
        }

        /////////////////////////////////////////////////////////////////////
        // ------------------------- Context ----------------------------- //
        /////////////////////////////////////////////////////////////////////


        
        Context::Context(Request&& req) noexcept :
            _method(req.method),
            _path(req.path),
            _version(req.version),
            _queries(req.queries),
            _params(req.params),
            _headers(req.headers)
        {}

        Method Context::get_method() const noexcept {
            return _method;
        }

        std::string_view Context::get_path() const noexcept{
            return _path;
        }

        std::string_view Context::get_payload() const noexcept {
            return _payload;
        }

        std::string_view Context::get_header(const std::string& key) const {
            const auto it = _headers.find(key);
            if (it != _headers.end()) {
                return it->second;
            }

            for (const auto& header : _headers) {
                if (same_header_name(header.first, key)) {
                    return header.second;
                }
            }

            return {};
        }

        std::string_view Context::get_query(const std::string& key) const {
            const auto it = _queries.find(key);
            return it != _queries.end() ? std::string_view(it->second) : std::string_view{};
        }

        std::string_view Context::get_param(const std::string& key) const {
            const auto it = _params.find(key);
            return it != _params.end() ? std::string_view(it->second) : std::string_view{};
        }

        void Context::set_param(std::string key, std::string value) noexcept {
            if (key.empty()) {
                return;
            }
            _params[std::move(key)] = std::move(value);
        }

        void Context::set_status(StatusCode status) noexcept {
            _status_code = status;
        }

        void Context::set_header(std::string key, std::string value) noexcept {
            if (!key.empty()) {
                _response_headers[std::move(key)] = std::move(value);
            }
        }

        void Context::set_body(std::string body) {
            _body = std::move(body);
        }

        std::string Context::response_to_bites() const {
            const StatusCode status = _error ? StatusCode::BadRequest : _status_code;
            const std::string_view body =
                (_error ? std::string_view(*_error) : std::string_view(_body));
            const std::string_view version =
                (_version == "HTTP/1.0" || _version == "HTTP/1.1")
                    ? std::string_view(_version)
                    : std::string_view("HTTP/1.1");

            std::ostringstream stream;
            stream << version << ' '
                   << static_cast<int>(status) << ' '
                   << reason_phrase(status) << "\r\n";

            // Content-Length считается при сериализации, чтобы он всегда совпадал с телом.
            for (const auto& header : _response_headers) {
                if (same_header_name(header.first, "Content-Length")) {
                    continue;
                }
                stream << header.first << ": " << header.second << "\r\n";
            }

            if (!has_header(_response_headers, "Connection")) {
                stream << "Connection: close\r\n";
            }

            stream << "Content-Length: " << body.size() << "\r\n";
            stream << "\r\n" << body;
            return stream.str();
        }

        bool Context::has_error() const noexcept {
            return _error.has_value();
        }

        std::string_view Context::error() const noexcept {
            return _error ? std::string_view(*_error) : std::string_view{};
        }
    }
}
