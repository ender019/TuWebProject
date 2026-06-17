#include "server/server.h"

int main() {
    TuWeb::Server s(8080);
    s.run();
    return 0;
}
