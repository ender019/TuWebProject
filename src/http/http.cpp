#include "http/http.hpp"

#include <algorithm>
#include <cctype>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace TuWeb {
    namespace Http {
        namespace {
            std::string trim(std::string_view value) {
                auto begin = value.begin();
                auto end = value.end();

                while (begin != end && std::isspace(static_cast<unsigned char>(*begin))) {
                    ++begin;
                }

                while (begin != end && std::isspace(static_cast<unsigned char>(*(end - 1)))) {
                    --end;
                }

                return std::string(begin, end);
            }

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
                return std::any_of(headers.begin(), headers.end(), [key](const auto& item) {
                    return same_header_name(item.first, key);
                });
            }

            std::string reason_phrase(StatusCode code) {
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

            void parse_query_string(std::string_view query,
                                    std::map<std::string, std::string>& target) {
                while (!query.empty()) {
                    const std::size_t amp = query.find('&');
                    const std::string_view pair = query.substr(0, amp);
                    const std::size_t eq = pair.find('=');

                    if (!pair.empty()) {
                        if (eq == std::string_view::npos) {
                            target.emplace(std::string(pair), "");
                        } else {
                            target.emplace(std::string(pair.substr(0, eq)),
                                           std::string(pair.substr(eq + 1)));
                        }
                    }

                    if (amp == std::string_view::npos) {
                        break;
                    }
                    query.remove_prefix(amp + 1);
                }
            }

            void remove_trailing_cr(std::string& line) {
                if (!line.empty() && line.back() == '\r') {
                    line.pop_back();
                }
            }
        }

        std::string_view Request::get_header(const std::string& key) const {
            const auto it = _headers.find(key);
            return it != _headers.end() ? std::string_view(it->second) : std::string_view{};
        }

        std::string_view Request::get_query(const std::string& key) const {
            const auto it = _queries.find(key);
            return it != _queries.end() ? std::string_view(it->second) : std::string_view{};
        }

        std::string_view Request::get_param(const std::string& key) const {
            const auto it = _params.find(key);
            return it != _params.end() ? std::string_view(it->second) : std::string_view{};
        }

        Request Request::from_bites(std::string bites) {
            Request request;

            std::size_t header_end = bites.find("\r\n\r\n");
            std::size_t separator_size = 4;
            if (header_end == std::string::npos) {
                header_end = bites.find("\n\n");
                separator_size = 2;
            }

            if (header_end == std::string::npos) {
                throw std::invalid_argument("HTTP request does not contain header terminator");
            }

            const std::string headers = bites.substr(0, header_end);
            request._body = bites.substr(header_end + separator_size);

            std::istringstream stream(headers);
            std::string line;
            if (!std::getline(stream, line)) {
                throw std::invalid_argument("HTTP request is empty");
            }
            remove_trailing_cr(line);

            std::string target;
            std::istringstream request_line(line);
            request_line >> request._method >> target >> request._version;
            if (request._method.empty() || target.empty() || request._version.empty()) {
                throw std::invalid_argument("invalid HTTP request line");
            }

            const std::size_t query_begin = target.find('?');
            if (query_begin == std::string::npos) {
                request._path = target;
            } else {
                request._path = target.substr(0, query_begin);
                parse_query_string(std::string_view(target).substr(query_begin + 1), request._queries);
            }

            while (std::getline(stream, line)) {
                remove_trailing_cr(line);
                if (line.empty()) {
                    continue;
                }

                const std::size_t colon = line.find(':');
                if (colon == std::string::npos) {
                    continue;
                }

                request._headers[trim(std::string_view(line).substr(0, colon))] =
                    trim(std::string_view(line).substr(colon + 1));
            }

            return request;
        }

        void Response::set_status(StatusCode status) {
            _status_code = status;
        }

        void Response::set_header(std::string key, std::string value) {
            if (key.empty() || value.empty()) return;
            _headers[key] = value;
        }

        Response::Response(StatusCode code, std::string body)
            : _version("HTTP/1.1"),
              _status_code(code),
              _body(std::move(body)) {}

        std::string Response::to_bites() const {
            std::ostringstream stream;
            stream << (_version.empty() ? "HTTP/1.1" : _version) << ' '
                   << static_cast<int>(_status_code) << ' '
                   << reason_phrase(_status_code) << "\r\n";

            for (const auto& header : _headers) {
                stream << header.first << ": " << header.second << "\r\n";
            }

            if (!has_header(_headers, "Content-Length")) {
                stream << "Content-Length: " << _body.size() << "\r\n";
            }

            stream << "\r\n" << _body;
            
            return stream.str();
        }
    }
}
