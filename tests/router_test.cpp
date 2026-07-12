#include "http/context.hpp"
#include "http/http.hpp"
#include "http/router.hpp"

#include <gtest/gtest.h>

#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace {
    TuWeb::Http::Request make_request(TuWeb::Http::Method method, std::string path) {
        TuWeb::Http::Request request;
        request.method = method;
        request.path = std::move(path);
        request.version = "HTTP/1.1";
        request.headers["Host"] = "localhost";
        return request;
    }

    std::string route_request(TuWeb::Http::Router& router, TuWeb::Http::Request request) {
        TuWeb::Http::Context context(std::move(request));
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
        make_request(TuWeb::Http::Method::GET, "/hello")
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
        make_request(TuWeb::Http::Method::GET, "/users/42")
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
        make_request(TuWeb::Http::Method::GET, "/missing")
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
        make_request(TuWeb::Http::Method::POST, "/items")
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
        make_request(TuWeb::Http::Method::GET, "/boom")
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
        make_request(TuWeb::Http::Method::GET, "/api/users/7")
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
