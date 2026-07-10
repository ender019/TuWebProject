#include "core/socket.hpp"
#include "http/http.hpp"
#include "http/router.hpp"

#include <gtest/gtest.h>

#include <cerrno>
#include <stdexcept>
#include <string>
#include <string_view>
#include <sys/socket.h>
#include <unistd.h>

namespace {
    class RequestSocket {
    public:
        explicit RequestSocket(std::string_view request)
            : _peer_fd(-1), _socket(create_socket_pair(_peer_fd)) {
            write_request(request);
            if (_socket.read() == -1) {
                throw std::runtime_error("failed to read request into LinkSocket");
            }
        }

        RequestSocket(const RequestSocket&) = delete;
        RequestSocket& operator=(const RequestSocket&) = delete;

        TuWeb::Core::LinkSocket* socket() noexcept {
            return &_socket;
        }

        ~RequestSocket() {
            if (_peer_fd != -1) {
                close(_peer_fd);
            }
        }

    private:
        static int create_socket_pair(int& peer_fd) {
            int fds[2] = {-1, -1};
            if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK, 0, fds) == -1) {
                throw std::runtime_error("socketpair failed");
            }

            peer_fd = fds[1];
            return fds[0];
        }

        void write_request(std::string_view request) const {
            while (!request.empty()) {
                const ssize_t written = write(_peer_fd, request.data(), request.size());
                if (written == -1) {
                    if (errno == EINTR) {
                        continue;
                    }
                    throw std::runtime_error("failed to write request to socketpair");
                }

                request.remove_prefix(static_cast<std::size_t>(written));
            }
        }

        int _peer_fd;
        TuWeb::Core::LinkSocket _socket;
    };

    std::string route_request(TuWeb::Http::Router& router, std::string_view request) {
        RequestSocket socket(request);
        TuWeb::Http::Context context(socket.socket());

        router.handle(context);

        return context.response_to_bites();
    }

    bool contains(std::string_view text, std::string_view part) {
        return text.find(part) != std::string_view::npos;
    }
}

TEST(HttpRouter, HandlesExactRoute) {
    TuWeb::Http::Router router;
    router.add_handler(TuWeb::Http::Method::GET, "/hello", [](TuWeb::Http::Context& context) {
        context.set_header("Content-Type", "text/plain");
        context.set_body("hello");
    });

    const std::string response = route_request(
        router,
        "GET /hello HTTP/1.1\r\nHost: localhost\r\n\r\n"
    );

    EXPECT_TRUE(contains(response, "HTTP/1.1 200 OK\r\n"));
    EXPECT_TRUE(contains(response, "Content-Type: text/plain\r\n"));
    EXPECT_TRUE(contains(response, "\r\n\r\nhello"));
}

TEST(HttpRouter, PassesPathParametersToHandler) {
    TuWeb::Http::Router router;
    router.add_handler(TuWeb::Http::Method::GET, "/users/{id}", [](TuWeb::Http::Context& context) {
        context.set_body("user=" + std::string(context.get_param("id")));
    });

    const std::string response = route_request(
        router,
        "GET /users/42 HTTP/1.1\r\nHost: localhost\r\n\r\n"
    );

    EXPECT_TRUE(contains(response, "HTTP/1.1 200 OK\r\n"));
    EXPECT_TRUE(contains(response, "\r\n\r\nuser=42"));
}

TEST(HttpRouter, ReturnsNotFoundForUnknownPath) {
    TuWeb::Http::Router router;
    router.add_handler(TuWeb::Http::Method::GET, "/known", [](TuWeb::Http::Context& context) {
        context.set_body("known");
    });

    const std::string response = route_request(
        router,
        "GET /missing HTTP/1.1\r\nHost: localhost\r\n\r\n"
    );

    EXPECT_TRUE(contains(response, "HTTP/1.1 404 Not Found\r\n"));
    EXPECT_TRUE(contains(response, "\r\n\r\nPath not found"));
}

TEST(HttpRouter, ReturnsMethodNotAllowedForKnownPathWithWrongMethod) {
    TuWeb::Http::Router router;
    router.add_handler(TuWeb::Http::Method::GET, "/items", [](TuWeb::Http::Context& context) {
        context.set_body("items");
    });

    const std::string response = route_request(
        router,
        "POST /items HTTP/1.1\r\nHost: localhost\r\nContent-Length: 0\r\n\r\n"
    );

    EXPECT_TRUE(contains(response, "HTTP/1.1 405 Method Not Allowed\r\n"));
    EXPECT_TRUE(contains(response, "\r\n\r\nMethod not allowed"));
}

TEST(HttpRouter, ConvertsHandlerExceptionToInternalServerError) {
    TuWeb::Http::Router router;
    router.add_handler(TuWeb::Http::Method::GET, "/boom", [](TuWeb::Http::Context&) {
        throw std::runtime_error("boom");
    });

    const std::string response = route_request(
        router,
        "GET /boom HTTP/1.1\r\nHost: localhost\r\n\r\n"
    );

    EXPECT_TRUE(contains(response, "HTTP/1.1 500 Internal Server Error\r\n"));
    EXPECT_TRUE(contains(response, "\r\n\r\nHandler error: boom"));
}

TEST(HttpRouter, AppliesParentMiddlewareToNestedGroup) {
    TuWeb::Http::Router router;
    auto api = router.group("/api");
    api.add_middleware([](TuWeb::Http::Handler next) {
        return [next](TuWeb::Http::Context& context) {
            context.set_header("X-Parent-Middleware", "true");
            next(context);
        };
    });

    auto users = api.group("/users");
    users.add_handler(TuWeb::Http::Method::GET, "/{id}", [](TuWeb::Http::Context& context) {
        context.set_body("nested=" + std::string(context.get_param("id")));
    });

    const std::string response = route_request(
        router,
        "GET /api/users/7 HTTP/1.1\r\nHost: localhost\r\n\r\n"
    );

    EXPECT_TRUE(contains(response, "HTTP/1.1 200 OK\r\n"));
    EXPECT_TRUE(contains(response, "X-Parent-Middleware: true\r\n"));
    EXPECT_TRUE(contains(response, "\r\n\r\nnested=7"));
}

TEST(HttpRouter, RejectsEmptyHandler) {
    TuWeb::Http::Router router;
    const TuWeb::Http::Handler handler;

    EXPECT_THROW(
        router.add_handler(TuWeb::Http::Method::GET, "/empty", handler),
        std::invalid_argument
    );
}

TEST(HttpRouter, RejectsDuplicateParameterNameInRoute) {
    TuWeb::Http::Router router;

    EXPECT_THROW(
        router.add_handler(TuWeb::Http::Method::GET, "/users/{id}/posts/{id}", [](TuWeb::Http::Context&) {}),
        std::runtime_error
    );
}
