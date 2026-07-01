#include "server.hpp"

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <sys/epoll.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <cctype>
#include <cstring>
#include <iostream>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "http/http.hpp"
#include "http/router.hpp"

constexpr int MAX_EVENTS = 1024;
constexpr size_t READ_CHUNK = 4096;

namespace {
    std::string_view trim(std::string_view value) {
        while (!value.empty() && std::isspace(static_cast<unsigned char>(value.front()))) {
            value.remove_prefix(1);
        }

        while (!value.empty() && std::isspace(static_cast<unsigned char>(value.back()))) {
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

    std::optional<size_t> parse_content_length(std::string_view headers) {
        while (!headers.empty()) {
            const size_t line_end = headers.find("\r\n");
            const std::string_view line = headers.substr(
                0,
                line_end == std::string_view::npos ? headers.size() : line_end
            );

            const size_t colon = line.find(':');
            if (colon != std::string_view::npos &&
                same_header_name(trim(line.substr(0, colon)), "Content-Length")) {
                const std::string value(trim(line.substr(colon + 1)));
                if (value.empty()) {
                    throw std::invalid_argument("empty Content-Length");
                }

                size_t parsed = 0;
                size_t consumed = 0;
                parsed = std::stoull(value, &consumed);
                if (consumed != value.size()) {
                    throw std::invalid_argument("invalid Content-Length");
                }

                return parsed;
            }

            if (line_end == std::string_view::npos) {
                break;
            }
            headers.remove_prefix(line_end + 2);
        }

        return std::nullopt;
    }

    std::optional<size_t> complete_request_size(std::string_view request) {
        const size_t header_end = request.find("\r\n\r\n");
        if (header_end == std::string_view::npos) {
            return std::nullopt;
        }

        const size_t header_size = header_end + 4;
        const std::string_view headers = request.substr(0, header_end);
        const size_t body_size = parse_content_length(headers).value_or(0);
        if (body_size > std::numeric_limits<size_t>::max() - header_size) {
            throw std::invalid_argument("Content-Length is too large");
        }
        const size_t request_size = header_size + body_size;

        if (request.size() < request_size) {
            return std::nullopt;
        }

        return request_size;
    }

    std::string error_response(TuWeb::Http::StatusCode status, std::string_view body) {
        std::string reason = "Bad Request";
        if (status == TuWeb::Http::StatusCode::InternalServerError) {
            reason = "Internal Server Error";
        }

        std::string response = "HTTP/1.1 ";
        response += std::to_string(static_cast<int>(status));
        response += ' ';
        response += reason;
        response += "\r\nContent-Type: text/plain\r\nContent-Length: ";
        response += std::to_string(body.size());
        response += "\r\nConnection: close\r\n\r\n";
        response += body;
        return response;
    }
}


namespace TuWeb {
    ////////////////////////////////////////////////////////////////////
    // ----------------------- Connection---------------------------- //
    ////////////////////////////////////////////////////////////////////

    Server::Connection::Connection(int client_fd) : fd(client_fd) {}

    ////////////////////////////////////////////////////////////////////
    // ------------------------- Server ----------------------------- //
    ////////////////////////////////////////////////////////////////////

    // -------------------- Приватные методы сервера --------------------
    void Server::close_connection(Connection* conn) {
        if (!conn) return;
        std::cout << "[info] closing connection fd=" << conn->fd << std::endl;
        epoll_ctl(_epoll_fd, EPOLL_CTL_DEL, conn->fd, nullptr);
        close(conn->fd);
        delete conn;
    }

    void Server::process(Server::Connection *conn, size_t request_size) {
        std::string_view view(conn->read_buffer.data(),
                              conn->read_buffer.size());
        std::string request_data(view.substr(0, request_size));
        std::string sresp;

        try {
            Http::Context context(request_data);
            _router.handle(context);
            sresp = context.response_to_bites();
        } catch (const std::exception& e) {
            std::cerr << "[error] bad request fd=" << conn->fd << ": " << e.what() << std::endl;
            sresp = error_response(Http::StatusCode::BadRequest, "Bad Request");
        } catch (...) {
            std::cerr << "[error] bad request fd=" << conn->fd << ": unknown parser error" << std::endl;
            sresp = error_response(Http::StatusCode::BadRequest, "Bad Request");
        }

        conn->write_buffer.assign(sresp.begin(), sresp.end());
        std::cout << "[request] fd=" << conn->fd << "\n"
                  << request_data.substr(0, request_data.find("\r\n\r\n") + 4)
                  << std::endl;
        
        conn->state = State::WRITING;
    }

    int Server::cread(Connection* conn) {
        bool eof = false;
        while (true) {
            size_t old_size = conn->read_buffer.size();
            conn->read_buffer.resize(old_size + READ_CHUNK);
            ssize_t n = read(conn->fd,
                             conn->read_buffer.data() + old_size,
                             READ_CHUNK);
            if (n > 0) {
                conn->read_buffer.resize(old_size + n);
                std::string_view view(conn->read_buffer.data(),
                                      conn->read_buffer.size());
                try {
                    const auto request_size = complete_request_size(view);
                    if (!request_size) {
                        continue;
                    }

                    // process(conn, *request_size);
                    _tp.add_task(std::bind(&Server::process, this, conn, *request_size));
                } catch (const std::exception& e) {
                    std::cerr << "[error] invalid request framing fd=" << conn->fd
                              << ": " << e.what() << std::endl;
                    const std::string sresp =
                        error_response(Http::StatusCode::BadRequest, "Bad Request");
                    conn->write_buffer.assign(sresp.begin(), sresp.end());
                    conn->state = State::WRITING;
                }

                // Меняем маску: теперь ждём EPOLLOUT (edge-triggered)
                epoll_event mod_ev{};
                mod_ev.events = EPOLLOUT | EPOLLET;
                mod_ev.data.ptr = conn;
                if (epoll_ctl(_epoll_fd, EPOLL_CTL_MOD, conn->fd, &mod_ev) == -1) {
                    std::perror("epoll_ctl: mod to write");
                    close_connection(conn);
                    return 1;  // соединение закрыто
                }
                break;  // выходим из цикла чтения
            } else if (n == 0) {
                conn->read_buffer.resize(old_size);
                eof = true;
                break;
            } else { // n == -1
                conn->read_buffer.resize(old_size);
                if (errno == EAGAIN || errno == EWOULDBLOCK) {
                    break;  // данных пока нет
                }
                std::perror("read");
                eof = true;
                break;
            }
        }

        if (eof) {
            close_connection(conn);
            return 1;
        }
        return 0;
    }

    void Server::cwrite(Connection* conn) {
        while (conn->write_offset < conn->write_buffer.size()) {
            ssize_t n = write(conn->fd,
                              conn->write_buffer.data() + conn->write_offset,
                              conn->write_buffer.size() - conn->write_offset);
            if (n > 0) {
                conn->write_offset += n;
            } else if (n == -1) {
                if (errno == EAGAIN || errno == EWOULDBLOCK) {
                    break; // ждём следующего EPOLLOUT
                }
                std::perror("write");
                close_connection(conn);
                return;
            }
        }

        if (conn->write_offset >= conn->write_buffer.size()) {
            std::cout << "[info] response sent to fd=" << conn->fd
                      << ", closing." << std::endl;
            close_connection(conn);
        }
    }
    // -------------------- Публичный конструктор --------------------
    Server::Server(int port) : _epoll_fd(-1), _listen_fd(-1), _port(port),
                               _router(Http::Router()),  _tp(0)
    {
        _listen_fd = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0);
        if (_listen_fd == -1) {
            std::perror("socket");
            return;
        }

        int opt = 1;
        if (setsockopt(_listen_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) == -1) {
            std::perror("setsockopt SO_REUSEADDR");
            close(_listen_fd);
            _listen_fd = -1;
            return;
        }

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = INADDR_ANY;
        addr.sin_port = htons(_port);

        if (bind(_listen_fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == -1) {
            std::perror("bind");
            close(_listen_fd);
            _listen_fd = -1;
            return;
        }

        if (listen(_listen_fd, SOMAXCONN) == -1) {
            std::perror("listen");
            close(_listen_fd);
            _listen_fd = -1;
            return;
        }

        _epoll_fd = epoll_create1(0);
        if (_epoll_fd == -1) {
            std::perror("epoll_create1");
            close(_listen_fd);
            _listen_fd = -1;
            return;
        }

        epoll_event ev{};
        ev.events = EPOLLIN;
        ev.data.fd = _listen_fd;   // для слушающего сокета используем fd
        if (epoll_ctl(_epoll_fd, EPOLL_CTL_ADD, _listen_fd, &ev) == -1) {
            std::perror("epoll_ctl: listen_fd");
            close(_epoll_fd);
            close(_listen_fd);
            _epoll_fd = -1;
            _listen_fd = -1;
            return;
        }

        _tp.start();
    }

    Http::Router& Server::setup_routing() {
        return _router;
    }


    // -------------------- Главный цикл --------------------
    int Server::run() {
        std::cout << "[info] Server launch on port " << _port << std::endl;
        // Если конструктор не смог инициализировать сервер — выходим
        if (_listen_fd == -1 || _epoll_fd == -1) {
            std::cerr << "[error] server not initialized" << std::endl;
            return 1;
        }

        std::vector<epoll_event> events(MAX_EVENTS);

        while (true) {
            int nfds = epoll_wait(_epoll_fd, events.data(), events.size(), -1);
            if (nfds == -1) {
                if (errno == EINTR) continue;
                std::perror("epoll_wait");
                break;
            }

            for (int i = 0; i < nfds; ++i) {
                // Для слушающего сокета мы положили fd, для клиентских — указатель
                if (events[i].data.fd == _listen_fd) {
                    // Принимаем все ожидающие соединения
                    while (true) {
                        sockaddr_in client_addr{};
                        socklen_t client_len = sizeof(client_addr);
                        int client_fd = accept4(_listen_fd,
                                                reinterpret_cast<sockaddr*>(&client_addr),
                                                &client_len,
                                                SOCK_NONBLOCK);
                        if (client_fd == -1) {
                            if (errno == EAGAIN || errno == EWOULDBLOCK) break;
                            std::perror("accept4");
                            break;
                        }

                        std::cout << "[info] accepted connection fd=" << client_fd << std::endl;

                        auto* conn = new Connection(client_fd);
                        epoll_event client_ev{};
                        client_ev.events = EPOLLIN | EPOLLET;
                        client_ev.data.ptr = conn;
                        if (epoll_ctl(_epoll_fd, EPOLL_CTL_ADD, client_fd, &client_ev) == -1) {
                            std::perror("epoll_ctl: add client");
                            close_connection(conn);
                            continue;
                        }
                    }
                } else {
                    // Клиентское соединение
                    auto* conn = static_cast<Connection*>(events[i].data.ptr);
                    uint32_t revents = events[i].events;

                    if (revents & (EPOLLERR | EPOLLHUP)) {
                        close_connection(conn);
                        continue;
                    }

                    if (conn->state == State::READING) {
                        if (cread(conn)) {
                            // соединение закрыто внутри cread
                            continue;
                        }
                    }

                    if (conn->state == State::WRITING) {
                        cwrite(conn);
                    }
                }
            }
        }
        return 0;
    }

    Server::~Server() {
        std::cout << "[info] Server shut down" << std::endl;
        _tp.stop();
        if (_listen_fd != -1) close(_listen_fd);
        if (_epoll_fd != -1) close(_epoll_fd);
    }

} // namespace TuWeb
