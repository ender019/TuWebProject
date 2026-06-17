#include "server/server.hpp"

int main() {
    TuWeb::Server s(8080);
    s.run();
    return 0;
}
