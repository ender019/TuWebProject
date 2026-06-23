#include "server/server.hpp"

#include <iostream>
#include <string>

namespace {
    TuWeb::Http::Middleware request_logger() {
        return [](TuWeb::Http::Handler next) {
            return [next](TuWeb::Http::Context& context) {
                std::cout << "[middleware] " << std::string(context.get_path()) << std::endl;
                next(context);
            };
        };
    }

    TuWeb::Http::Middleware require_token(std::string token) {
        return [token = std::move(token)](TuWeb::Http::Handler next) {
            return [token, next](TuWeb::Http::Context& context) {
                if (context.get_header("X-Auth-Token") != token) {
                    context.set_status(TuWeb::Http::StatusCode::Unauthorized);
                    context.set_header("Content-Type", "text/plain");
                    context.set_body("Unauthorized");
                    return;
                }

                next(context);
            };
        };
    }

    void public_endpoint(TuWeb::Http::Context& context) {
        context.set_status(TuWeb::Http::StatusCode::OK);
        context.set_header("Content-Type", "text/plain");
        context.set_body("Public endpoint");
    }

    void private_endpoint(TuWeb::Http::Context& context) {
        context.set_status(TuWeb::Http::StatusCode::OK);
        context.set_header("Content-Type", "text/plain");
        context.set_body("Private endpoint");
    }
}

int main() {
    TuWeb::Server server(8080);
    auto& router = server.setup_routing();

    router.add_handler(TuWeb::Http::Method::GET, "/public", public_endpoint);

    auto api = router.group("/api");
    api.add_middleware(require_token("secret"));
    api.add_middleware(request_logger());
    api.add_handler(TuWeb::Http::Method::GET, "/private", private_endpoint);

    return server.run();
}
