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

    TuWeb::Http::Response route_request(TuWeb::Http::Router& router, TuWeb::Http::Request request) {
        TuWeb::Http::Context context(std::move(request));
        router.handle(context);

        return context.response();
    }
}

TEST(HttpRouter, HandlesExactRoute) {
    TuWeb::Http::Router router;
    router.add_handler(TuWeb::Http::Method::GET, "/hello", [](TuWeb::Http::Context& context) {
        context.set_header("Content-Type", "text/plain");
        context.set_body("hello");
    });

    const TuWeb::Http::Response response = route_request(
        router,
        make_request(TuWeb::Http::Method::GET, "/hello")
    );

    auto it = response.headers.find("Content-Type");
    EXPECT_TRUE(response.status == TuWeb::Http::StatusCode::OK);
    EXPECT_TRUE(response.version == "HTTP/1.1");
    EXPECT_TRUE(response.headers.size() == 1);
    EXPECT_TRUE(it == response.headers.end());
    EXPECT_TRUE(it != response.headers.end());
    EXPECT_TRUE(it->second == "text/plain");
    EXPECT_TRUE(response.body == "hello");
}

TEST(HttpRouter, PassesPathParametersToHandler) {
    TuWeb::Http::Router router;
    router.add_handler(TuWeb::Http::Method::GET, "/users/{id}", [](TuWeb::Http::Context& context) {
        context.set_body("user=" + std::string(context.get_param("id")));
    });

    const TuWeb::Http::Response response = route_request(
        router,
        make_request(TuWeb::Http::Method::GET, "/users/42")
    );

    EXPECT_TRUE(response.status == TuWeb::Http::StatusCode::OK);
    EXPECT_TRUE(response.version == "HTTP/1.1");
    EXPECT_TRUE(response.body == "user=42");
}

TEST(HttpRouter, ReturnsNotFoundForUnknownPath) {
    TuWeb::Http::Router router;
    router.add_handler(TuWeb::Http::Method::GET, "/known", [](TuWeb::Http::Context& context) {
        context.set_body("known");
    });

    const TuWeb::Http::Response response = route_request(
        router,
        make_request(TuWeb::Http::Method::GET, "/missing")
    );

    EXPECT_TRUE(response.status == TuWeb::Http::StatusCode::NotFound);
    EXPECT_TRUE(response.version == "HTTP/1.1");
    EXPECT_TRUE(response.body == "Path not found");
}

TEST(HttpRouter, ReturnsMethodNotAllowedForKnownPathWithWrongMethod) {
    TuWeb::Http::Router router;
    router.add_handler(TuWeb::Http::Method::GET, "/items", [](TuWeb::Http::Context& context) {
        context.set_body("items");
    });

    const TuWeb::Http::Response response = route_request(
        router,
        make_request(TuWeb::Http::Method::POST, "/items")
    );

    EXPECT_TRUE(response.status == TuWeb::Http::StatusCode::MethodNotAllowed);
    EXPECT_TRUE(response.version == "HTTP/1.1");
    EXPECT_TRUE(response.body == "Method not allowed");
}

TEST(HttpRouter, ConvertsHandlerExceptionToInternalServerError) {
    TuWeb::Http::Router router;
    router.add_handler(TuWeb::Http::Method::GET, "/boom", [](TuWeb::Http::Context&) {
        throw std::runtime_error("boom");
    });

    const TuWeb::Http::Response response = route_request(
        router,
        make_request(TuWeb::Http::Method::GET, "/boom")
    );

    EXPECT_TRUE(response.status == TuWeb::Http::StatusCode::InternalServerError);
    EXPECT_TRUE(response.version == "HTTP/1.1");
    EXPECT_TRUE(response.body == "Handler error: boom");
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

    const TuWeb::Http::Response response = route_request(
        router,
        make_request(TuWeb::Http::Method::GET, "/api/users/7")
    );
    auto it = response.headers.find("X-Parent-Middleware");
    EXPECT_TRUE(response.status == TuWeb::Http::StatusCode::OK);
    EXPECT_TRUE(response.version == "HTTP/1.1");
    EXPECT_TRUE(response.headers.size() == 1);
    EXPECT_TRUE(it != response.headers.end());
    EXPECT_TRUE(it->second == "true");
    EXPECT_TRUE(response.body == "nested=7");
}
