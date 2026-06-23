#include "server/server.hpp"

#include <string>

namespace {
    void echo_body(TuWeb::Http::Context& context) {
        const std::string body(context.get_payload());

        context.set_status(TuWeb::Http::StatusCode::OK);
        context.set_header("Content-Type", "text/plain");
        context.set_body(
            "Body size: " + std::to_string(body.size()) +
            "\nBody: " + body
        );
    }
}

int main() {
    TuWeb::Server server(8080);
    auto& router = server.setup_routing();

    router.add_handler(TuWeb::Http::Method::POST, "/echo", echo_body);

    return server.run();
}
