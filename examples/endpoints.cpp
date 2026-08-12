#include "server/server.hpp"

#include <string>
#include <utility>

namespace {
    void get_without_body(TuWeb::Http::Context& context) {
        context.set_status(TuWeb::Http::StatusCode::OK);
        context.set_header("Content-Type", "text/plain");
        context.set_body("GET request received");
    }

    void post_without_response_body(TuWeb::Http::Context& context) {
        // Обработчик читает тело запроса, но подтверждает обработку ответом без тела.
        const std::string request_body(context.get_payload());
        context.set_status(TuWeb::Http::StatusCode::NoContent);
        context.set_header("X-Received-Bytes", std::to_string(request_body.size()));
    }

    void echo_post(TuWeb::Http::Context& context) {
        context.set_status(TuWeb::Http::StatusCode::OK);
        context.set_header("Content-Type", "text/plain");
        context.set_body(std::string(context.get_payload()));
    }

    TuWeb::Http::Middleware echo_through_middleware() {
        return [](TuWeb::Http::Handler next) {
            return [next = std::move(next)](TuWeb::Http::Context& context) {
                next(context);

                // Middleware формирует echo-ответ после выполнения основного обработчика.
                context.set_header("X-Echo-Source", "middleware");
                context.set_body(std::string(context.get_payload()));
            };
        };
    }

    void middleware_echo_endpoint(TuWeb::Http::Context& context) {
        context.set_status(TuWeb::Http::StatusCode::OK);
        context.set_header("Content-Type", "text/plain");
    }
}

int main() {
    TuWeb::Server server{};
    auto& router = server.setup_routing();

    router.add_handler(TuWeb::Http::Method::GET, "/get", get_without_body);
    router.add_handler(
        TuWeb::Http::Method::POST,
        "/submit",
        post_without_response_body
    );
    router.add_handler(TuWeb::Http::Method::POST, "/echo", echo_post);

    auto middleware_routes = router.group("/middleware");
    middleware_routes.add_middleware(echo_through_middleware());
    middleware_routes.add_handler(
        TuWeb::Http::Method::POST,
        "/echo",
        middleware_echo_endpoint
    );

    return server.run();
}
