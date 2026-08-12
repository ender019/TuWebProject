#include "http/context.hpp"
#include "http/http.hpp"

#include <algorithm>
#include <cctype>
#include <string>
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
        }

        /////////////////////////////////////////////////////////////////////
        // ------------------------- Context ----------------------------- //
        /////////////////////////////////////////////////////////////////////


        
        Context::Context(Request&& req) noexcept :
            _method(req.method),
            _path(std::move(req.path)),
            _version(std::move(req.version)),
            _queries(std::move(req.queries)),
            _params(std::move(req.params)),
            _headers(std::move(req.headers)),
            _payload(std::move(req.body))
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

        Http::Response Context::response() const noexcept {
            const auto status = _error ? StatusCode::BadRequest : _status_code;

            return Http::Response{
                status,
                (_version == "HTTP/1.0" || _version == "HTTP/1.1")
                    ? _version
                    : "HTTP/1.1",
                _response_headers,
                _error ? *_error : _body
            };
        }

        bool Context::has_error() const noexcept {
            return _error.has_value();
        }

        std::string_view Context::error() const noexcept {
            return _error ? std::string_view(*_error) : std::string_view{};
        }
    }
}
