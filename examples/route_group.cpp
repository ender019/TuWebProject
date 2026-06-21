#include "server/server.hpp"

#include <string>

namespace {
    void users_index(TuWeb::Http::Context& context) {
        context.set_status(TuWeb::Http::StatusCode::OK);
        context.set_header("Content-Type", "text/plain");
        context.set_body("Users index");
    }

    void user_profile(TuWeb::Http::Context& context) {
        context.set_status(TuWeb::Http::StatusCode::OK);
        context.set_header("Content-Type", "text/plain");
        context.set_body("User profile: " + std::string(context.get_param("user_id")));
    }

    void user_post(TuWeb::Http::Context& context) {
        context.set_status(TuWeb::Http::StatusCode::OK);
        context.set_header("Content-Type", "text/plain");
        context.set_body(
            "User " + std::string(context.get_param("user_id")) +
            ", post " + std::string(context.get_param("post_id"))
        );
    }
}

int main() {
    TuWeb::Server server(8080);
    auto& router = server.setup_routing();

    auto api = router.group("/api");
    auto users = api.group("/users");
    users.add_handler(TuWeb::Http::Method::GET, "/", users_index);

    auto user = users.group("/{user_id}");
    user.add_handler(TuWeb::Http::Method::GET, "/", user_profile);
    user.add_handler(TuWeb::Http::Method::GET, "/posts/{post_id}", user_post);

    return server.run();
}
