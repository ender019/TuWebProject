#include "http/parser.hpp"

#include <algorithm>
#include <any>
#include <cctype>
#include <limits>
#include <sstream>
#include <utility>

namespace TuWeb {
    namespace Http {
        namespace {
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

                auto it = headers.find("Content-Length");
                if (it != headers.end()) {
                    return parse_size(it->second, body_size);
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

        int Parser::parse(Core::Connection *conn) const noexcept {
            if (conn == nullptr) {
                return -1;
            }

            Request* request = std::any_cast<Request>(&conn->get_context());
            if (request == nullptr) {
                conn->update_context(Request{});
                request = std::any_cast<Request>(&conn->get_context());
            }

            const std::string ibuf = conn->get_input();
            std::string_view input(ibuf);

            switch (request->pstatus) {
            case ParseStatus::Method: {
                const std::size_t delimiter = input.find(' ');
                if (delimiter == std::string::npos) {
                    return input.find('\n') == std::string::npos ? 0 : -1;
                }
                if (delimiter == 0 || input.substr(0, delimiter).find_first_of("\r\n\t") !=
                                          std::string::npos) {
                    return -1;
                }

                request->method = method_from_string(input.substr(0, delimiter));
                conn->consume_input(delimiter + 1);
                input.remove_prefix(delimiter + 1);
                request->pstatus = ParseStatus::Path;
                [[fallthrough]];
            }

            case ParseStatus::Path: {
                const std::size_t delimiter = input.find(' ');
                if (delimiter == std::string::npos) {
                    return input.find('\n') == std::string::npos ? 0 : -1;
                }
                if (delimiter == 0 || input.substr(0, delimiter).find_first_of("\r\n\t") !=
                                          std::string::npos) {
                    return -1;
                }

                std::string_view target = input.substr(0, delimiter);
                const std::size_t query_begin = target.find('?');
                request->path = std::string(target.substr(0, query_begin));
                if (request->path.empty()) {
                    return -1;
                }
                if (query_begin != std::string_view::npos) {
                    parse_query_string(target.substr(query_begin + 1), request->queries);
                }

                conn->consume_input(delimiter + 1);
                input.remove_prefix(delimiter + 1);
                request->pstatus = ParseStatus::Version;
                [[fallthrough]];
            }

            case ParseStatus::Version: {
                const std::size_t line_end = input.find('\n');
                if (line_end == std::string::npos) {
                    return 0;
                }

                std::string_view version = input.substr(0, line_end);
                if (!version.empty() && version.back() == '\r') {
                    version.remove_suffix(1);
                }
                if (version != "HTTP/1.0" && version != "HTTP/1.1") {
                    return -1;
                }

                request->version = std::string(version);
                conn->consume_input(line_end + 1);
                input.remove_prefix(line_end + 1);
                request->pstatus = ParseStatus::Headers;
                [[fallthrough]];
            }

            case ParseStatus::Headers: {
                std::size_t line_end = input.find('\n');
                while (line_end != std::string::npos) {
                    std::string_view line = input.substr(0, line_end);
                    if (!line.empty() && line.back() == '\r') {
                        line.remove_suffix(1);
                    }

                    if (line.empty()) {
                        std::size_t body_size = 0;
                        if (!parse_content_length(request->headers, body_size)) {
                            return -1;
                        }

                        conn->consume_input(line_end + 1);
                        input.remove_prefix(line_end + 1);
                        request->pstatus = body_size == 0
                            ? ParseStatus::Ready
                            : ParseStatus::Body;
                        break;
                    }

                    const std::size_t colon = line.find(':');
                    if (colon == std::string_view::npos) {
                        return -1;
                    }

                    const std::string name(trim_view(line.substr(0, colon)));
                    if (name.empty() || name.find_first_of(" \t\r\n") != std::string::npos) {
                        return -1;
                    }

                    // Заголовок сохраняется только после полной проверки строки.
                    request->headers[name] = std::string(trim_view(line.substr(colon + 1)));
                    conn->consume_input(line_end + 1);
                    input.remove_prefix(line_end + 1);
                    line_end = input.find('\n');
                }

                if (request->pstatus == ParseStatus::Headers) {
                    return 0;
                }
                if (request->pstatus == ParseStatus::Ready) {
                    return 1;
                }
                [[fallthrough]];
            }

            case ParseStatus::Body: {
                std::size_t body_size = 0;
                if (!parse_content_length(request->headers, body_size)) {
                    return -1;
                }
                if (input.size() < body_size) {
                    return 0;
                }

                // Берём ровно Content-Length байтов, оставляя следующий запрос в буфере.
                request->body.assign(input.data(), body_size);
                conn->consume_input(body_size);
                request->pstatus = ParseStatus::Ready;
                [[fallthrough]];
            }

            case ParseStatus::Ready:
                return 1;
            }

            return 1;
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
