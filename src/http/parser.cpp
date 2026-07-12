#include "http/parser.hpp"

#include <algorithm>
#include <cctype>
#include <limits>
#include <sstream>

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

            std::string_view trim_view(std::string_view value) {
                while (!value.empty() &&
                       std::isspace(static_cast<unsigned char>(value.front()))) {
                    value.remove_prefix(1);
                }

                while (!value.empty() &&
                       std::isspace(static_cast<unsigned char>(value.back()))) {
                    value.remove_suffix(1);
                }

                return value;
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

            Method method_from_string(std::string_view method) {
                if (method == "GET") return Method::GET;
                if (method == "POST") return Method::POST;
                if (method == "PUT") return Method::PUT;
                if (method == "DELETE") return Method::DELETE;
                if (method == "HEAD") return Method::HEAD;
                if (method == "OPTIONS") return Method::OPTIONS;
                if (method == "PATCH") return Method::PATCH;
                if (method == "CONNECT") return Method::CONNECT;
                if (method == "TRACE") return Method::TRACE;
                return Method::Unknown;
            }

            void parse_query_string(
                    std::string_view query,
                    std::map<std::string, std::string>& target
            ) {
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

            bool parse_size(std::string_view value, std::size_t& result) {
                if (value.empty()) {
                    return false;
                }

                result = 0;
                for (const char ch : value) {
                    if (!std::isdigit(static_cast<unsigned char>(ch))) {
                        return false;
                    }

                    const std::size_t digit = static_cast<std::size_t>(ch - '0');
                    if (result > (std::numeric_limits<std::size_t>::max() - digit) / 10) {
                        return false;
                    }
                    result = result * 10 + digit;
                }

                return true;
            }

            bool parse_content_length(std::string_view headers, std::size_t& body_size) {
                body_size = 0;

                while (!headers.empty()) {
                    const std::size_t line_end = headers.find('\n');
                    std::string_view line = headers.substr(
                        0,
                        line_end == std::string_view::npos ? headers.size() : line_end
                    );

                    if (!line.empty() && line.back() == '\r') {
                        line.remove_suffix(1);
                    }

                    const std::size_t colon = line.find(':');
                    if (colon != std::string_view::npos &&
                        same_header_name(trim_view(line.substr(0, colon)), "Content-Length")) {
                        return parse_size(trim_view(line.substr(colon + 1)), body_size);
                    }

                    if (line_end == std::string_view::npos) {
                        break;
                    }
                    headers.remove_prefix(line_end + 1);
                }

                return true;
            }

            void remove_trailing_cr(std::string& line) {
                if (!line.empty() && line.back() == '\r') {
                    line.pop_back();
                }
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
        // -------------------------- Parser ----------------------------- //
        /////////////////////////////////////////////////////////////////////

        int Parser::check(std::string_view buf) const noexcept {
            std::size_t header_end = buf.find("\r\n\r\n");
            std::size_t separator_size = 4;

            if (header_end == std::string_view::npos) {
                header_end = buf.find("\n\n");
                separator_size = 2;
            }

            if (header_end == std::string_view::npos) {
                return 0;
            }

            const std::string_view headers = buf.substr(0, header_end);
            const std::size_t request_line_end = headers.find('\n');
            std::string_view request_line = headers.substr(
                0,
                request_line_end == std::string_view::npos ? headers.size() : request_line_end
            );
            if (!request_line.empty() && request_line.back() == '\r') {
                request_line.remove_suffix(1);
            }

            // Валидируем минимальную request-line до парсинга, чтобы синтаксические ошибки стали 400.
            std::size_t first_space = request_line.find(' ');
            if (first_space == std::string_view::npos || first_space == 0) {
                return -1;
            }

            while (first_space < request_line.size() && request_line[first_space] == ' ') {
                ++first_space;
            }

            const std::size_t second_space = request_line.find(' ', first_space);
            if (second_space == std::string_view::npos || second_space == first_space) {
                return -1;
            }

            std::size_t version_begin = second_space;
            while (version_begin < request_line.size() && request_line[version_begin] == ' ') {
                ++version_begin;
            }
            if (version_begin == request_line.size()) {
                return -1;
            }

            std::size_t body_size = 0;
            if (!parse_content_length(headers, body_size)) {
                return -1;
            }

            const std::size_t header_size = header_end + separator_size;
            if (body_size > std::numeric_limits<std::size_t>::max() - header_size) {
                return -1;
            }

            const std::size_t request_size = header_size + body_size;
            if (buf.size() < request_size) {
                return 0;
            }

            // Обрезаем view до одного HTTP-запроса, чтобы следующий запрос в буфере не попал в body.
            buf = buf.substr(0, request_size);
            return 1;
        }

        std::variant<Request, std::string> Parser::parse(std::string_view buf) const noexcept {
            const int request_state = check(buf);
            if (request_state == 0) {
                return "HTTP request is incomplete";
            }
            if (request_state == -1) {
                return "invalid HTTP request";
            }

            std::size_t header_end = buf.find("\r\n\r\n");
            std::size_t separator_size = 4;
            if (header_end == std::string_view::npos) {
                header_end = buf.find("\n\n");
                separator_size = 2;
            }

            if (header_end == std::string_view::npos) {
                return "HTTP request does not contain header terminator";
            }

            Request req;

            const std::string headers(buf.data(), header_end);
            std::size_t body_size = 0;
            if (!parse_content_length(std::string_view(headers), body_size)) {
                return "invalid HTTP request";
            }
            // Payload берётся строго по Content-Length, чтобы следующие запросы в буфере не попали в тело.
            req.body = buf.substr(header_end + separator_size, body_size);

            std::istringstream stream(headers);
            std::string line;
            if (!std::getline(stream, line)) {
                return "HTTP request is empty";
            }
            remove_trailing_cr(line);

            std::string method;
            std::string target;
            std::istringstream request_line(line);
            request_line >> method >> target >> req.version;
            if (method.empty() || target.empty() || req.version.empty()) {
                return "invalid HTTP request line";
            }

            req.method = method_from_string(method);

            const std::size_t query_begin = target.find('?');
            if (query_begin == std::string::npos) {
                req.path = target;
            } else {
                req.path = target.substr(0, query_begin);
                parse_query_string(std::string_view(target).substr(query_begin + 1), req.queries);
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

                req.headers[trim(std::string_view(line).substr(0, colon))] =
                    trim(std::string_view(line).substr(colon + 1));
            }

            return req;
        }

        std::string Parser::build(Http::Response resp) const noexcept {

            std::ostringstream stream;
            stream << resp.version << ' '
                   << static_cast<int>(resp.status) << ' '
                   << reason_phrase(resp.status) << "\r\n";

            // Content-Length считается при сериализации, чтобы он всегда совпадал с телом.
            for (const auto& header : resp.headers) {
                if (same_header_name(header.first, "Content-Length")) {
                    continue;
                }
                stream << header.first << ": " << header.second << "\r\n";
            }

            if (!has_header(resp.headers, "Connection")) {
                stream << "Connection: close\r\n";
            }

            stream << "Content-Length: " << resp.body.size() << "\r\n";
            stream << "\r\n" << resp.body;
            return stream.str();
        }

        std::string Parser::error(std::string&& err) const noexcept {
            return  "HTTP/1.1 400 Bad Request\r\n"
                    "Content-Type: text/plain\r\n"
                    "Content-Length: " + std::to_string(err.size()) + "\r\n"
                    "Connection: close\r\n"
                    "\r\n" +
                    err;
        }
    }
}
