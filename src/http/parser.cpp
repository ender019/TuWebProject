#include "http/parser.hpp"

#include <algorithm>
#include <any>
#include <cctype>
#include <exception>
#include <limits>
#include <sstream>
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

            bool parse_content_length(
                    const std::unordered_map<std::string, std::string>& headers,
                    std::size_t& body_size
            ) {
                body_size = 0;

                for (const auto& header : headers) {
                    if (same_header_name(header.first, "Content-Length")) {
                        return parse_size(trim_view(header.second), body_size);
                    }
                }

                return true;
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

        std::optional<std::string> Parser::parse(Core::Connection *conn) const noexcept {
            if (conn == nullptr) {
                return "connection is null";
            }

            try {
                Request* request = std::any_cast<Request>(&conn->get_context());
                if (request == nullptr) {
                    conn->update_context(Request{});
                    request = std::any_cast<Request>(&conn->get_context());
                }

                const std::string input = conn->get_input();

                switch (request->pstatus) {
                case ParseStatus::Method: {
                    const std::size_t delimiter = input.find(' ');
                    if (delimiter == std::string::npos) {
                        return input.find('\n') == std::string::npos
                            ? std::nullopt
                            : std::optional<std::string>("invalid HTTP method");
                    }
                    if (delimiter == 0 || input.substr(0, delimiter).find_first_of("\r\n\t") !=
                                              std::string::npos) {
                        return "invalid HTTP method";
                    }

                    request->method = method_from_string(
                        std::string_view(input).substr(0, delimiter)
                    );
                    conn->consume_input(delimiter + 1);
                    request->pstatus = ParseStatus::Path;
                }

                case ParseStatus::Path: {
                    const std::size_t delimiter = input.find(' ');
                    if (delimiter == std::string::npos) {
                        return input.find('\n') == std::string::npos
                            ? std::nullopt
                            : std::optional<std::string>("invalid request target");
                    }
                    if (delimiter == 0 || input.substr(0, delimiter).find_first_of("\r\n\t") !=
                                              std::string::npos) {
                        return "invalid request target";
                    }

                    const std::string_view target(input.data(), delimiter);
                    const std::size_t query_begin = target.find('?');
                    request->path = std::string(target.substr(0, query_begin));
                    if (request->path.empty()) {
                        return "invalid request target";
                    }
                    if (query_begin != std::string_view::npos) {
                        parse_query_string(target.substr(query_begin + 1), request->queries);
                    }

                    conn->consume_input(delimiter + 1);
                    request->pstatus = ParseStatus::Version;
                }

                case ParseStatus::Version: {
                    const std::size_t line_end = input.find('\n');
                    if (line_end == std::string::npos) {
                        return std::nullopt;
                    }

                    std::string_view version(input.data(), line_end);
                    if (!version.empty() && version.back() == '\r') {
                        version.remove_suffix(1);
                    }
                    if (version != "HTTP/1.0" && version != "HTTP/1.1") {
                        return "unsupported HTTP version";
                    }

                    request->version = std::string(version);
                    conn->consume_input(line_end + 1);
                    request->pstatus = ParseStatus::Headers;
                }

                case ParseStatus::Headers: {
                    const std::size_t line_end = input.find('\n');
                    if (line_end == std::string::npos) {
                        return std::nullopt;
                    }

                    std::string_view line(input.data(), line_end);
                    if (!line.empty() && line.back() == '\r') {
                        line.remove_suffix(1);
                    }

                    if (line.empty()) {
                        std::size_t body_size = 0;
                        if (!parse_content_length(request->headers, body_size)) {
                            return "invalid Content-Length header";
                        }

                        conn->consume_input(line_end + 1);
                        request->pstatus = body_size == 0
                            ? ParseStatus::Ready
                            : ParseStatus::Body;
                    }

                    const std::size_t colon = line.find(':');
                    if (colon == std::string_view::npos) {
                        return "invalid HTTP header";
                    }

                    const std::string name = trim(line.substr(0, colon));
                    if (name.empty() || name.find_first_of(" \t\r\n") != std::string::npos) {
                        return "invalid HTTP header name";
                    }

                    // Заголовок сохраняется только после полной проверки строки.
                    request->headers[name] = trim(line.substr(colon + 1));
                    conn->consume_input(line_end + 1);
                }

                case ParseStatus::Body: {
                    std::size_t body_size = 0;
                    if (!parse_content_length(request->headers, body_size)) {
                        return "invalid Content-Length header";
                    }
                    if (input.size() < body_size) {
                        return std::nullopt;
                    }

                    // Берём ровно Content-Length байтов, оставляя следующий запрос в буфере.
                    request->body.assign(input.data(), body_size);
                    conn->consume_input(body_size);
                    request->pstatus = ParseStatus::Ready;
                }

                case ParseStatus::Ready: break;
                }
            } catch (const std::exception& exception) {
                return exception.what();
            }

            return std::nullopt;
        }

        std::optional<Context> Parser::get_context(Core::Connection *conn) const noexcept {
            if (conn == nullptr) {
                return std::nullopt;
            }

            Request* request = std::any_cast<Request>(&conn->get_context());
            if (request == nullptr || request->pstatus != ParseStatus::Ready) {
                return std::nullopt;
            }

            Context context(std::move(*request));
            request->pstatus = ParseStatus::Method;
            return context;
        }

        void Parser::build(Core::Connection *conn, Context &ctx) const noexcept {

            auto resp = ctx.response();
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
            conn->set_output(stream.str());
        }

        void Parser::error(Core::Connection *conn, std::string &&err) const noexcept {
            if (err.empty()) {
                conn->set_output(
                        "HTTP/1.1 500 Internal Server Error\r\n"
                        "Content-Type: text/plain\r\n"
                        "Content-Length: 26\r\n"
                        "Connection: close\r\n"
                        "\r\n"
                        "Server error while parsing"
                );
                return;
            }
            conn->set_output(
                    "HTTP/1.1 400 Bad Request\r\n"
                    "Content-Type: text/plain\r\n"
                    "Content-Length: " + std::to_string(err.size()) + "\r\n"
                    "Connection: close\r\n"
                    "\r\n" +
                    err
            );
        }
    }
}
