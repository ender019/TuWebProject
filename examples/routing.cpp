#include "server/server.hpp"

#include <string>

namespace {
    void index(TuWeb::Http::Context& context) {
        context.set_status(TuWeb::Http::StatusCode::OK);
        context.set_header("Content-Type", "text/plain");
        context.set_body("Hello from /");
    }

    void user_by_id(TuWeb::Http::Context& context) {
        context.set_status(TuWeb::Http::StatusCode::OK);
        context.set_header("Content-Type", "text/plain");
        context.set_body("User id: " + std::string(context.get_param("id")));
    }
}

int main() {
    TuWeb::Server server(8080);
    auto& router = server.setup_routing();

    router.add_handler(TuWeb::Http::Method::GET, "/", index);
    router.add_handler(TuWeb::Http::Method::GET, "/users/{id}", user_by_id);

    return server.run();
}
