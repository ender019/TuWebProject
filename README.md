# TuWeb

TuWeb - простой учебный HTTP-сервер на C++17 с неблокирующим `epoll`, маршрутизацией, path-параметрами, группами маршрутов и middleware.

## Возможности

- (Пока нет)Неблокирующий TCP-сервер на Linux `epoll`.
- Разбор HTTP-запроса в `TuWeb::Http::Context`.
- Роутинг по HTTP-методу и пути.
- Path-параметры вида `{id}`.
- Группы маршрутов через `RouterGroup`.
- Middleware-цепочки через `std::function`.
- Чтение тела запроса по `Content-Length`.
- Примеры для базового сервера, роутинга, групп, middleware и request body.

## Требования

- Linux.
- CMake 3.14+.
- Компилятор C++17.

## Сборка

```bash
cmake -B build
cmake --build build
```

Сборка примеров включена по умолчанию. Чтобы собрать только библиотеку:

```bash
cmake -B build -DBUILD_EXAMPLES=OFF
cmake --build build
```

## Быстрый старт

```cpp
#include "server/server.hpp"

void index(TuWeb::Http::Context& context) {
    context.set_status(TuWeb::Http::StatusCode::OK);
    context.set_header("Content-Type", "text/plain");
    context.set_body("Hello from TuWeb");
}

int main() {
    TuWeb::Server server(8080);
    auto& router = server.setup_routing();

    router.add_handler(TuWeb::Http::Method::GET, "/", index);

    return server.run();
}
```

## Роутинг

Маршрут с параметром:

```cpp
void user_by_id(TuWeb::Http::Context& context) {
    context.set_status(TuWeb::Http::StatusCode::OK);
    context.set_header("Content-Type", "text/plain");
    context.set_body("User id: " + std::string(context.get_param("id")));
}

router.add_handler(TuWeb::Http::Method::GET, "/users/{id}", user_by_id);
```

Проверка:

```bash
curl -i http://localhost:8080/users/42
```

## Группы маршрутов

```cpp
auto api = router.group("/api");
auto users = api.group("/users");
auto user = users.group("/{user_id}");

user.add_handler(TuWeb::Http::Method::GET, "/profile", user_profile);
```

Для запроса `/api/users/42/profile` параметр доступен так:

```cpp
context.get_param("user_id");
```

## Middleware

Middleware принимает следующий `Handler` и возвращает новый `Handler`.

```cpp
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

auto api = router.group("/api");
api.add_middleware(require_token("secret"));
api.add_handler(TuWeb::Http::Method::GET, "/private", private_endpoint);
```

Проверка:

```bash
curl -i -H 'X-Auth-Token: secret' http://localhost:8080/api/private
```

## Тело запроса

Тело входящего запроса доступно через `Context::get_payload()`.

```cpp
void echo_body(TuWeb::Http::Context& context) {
    const std::string body(context.get_payload());

    context.set_status(TuWeb::Http::StatusCode::OK);
    context.set_header("Content-Type", "text/plain");
    context.set_body("Body: " + body);
}

router.add_handler(TuWeb::Http::Method::POST, "/echo", echo_body);
```

Проверка:

```bash
curl -i -X POST http://localhost:8080/echo -d 'hello body'
```

## Примеры

После сборки исполняемые файлы находятся в `build/examples/`.

```bash
./build/examples/simple
./build/examples/routing
./build/examples/route_group
./build/examples/middleware
./build/examples/request_body
```

Примеры используют порт `8080`, поэтому запускайте их по одному.

## Структура проекта

```text
src/server/   - TCP-сервер и event loop
src/http/     - HTTP-контекст, роутер, группы и middleware
src/core/     - вспомогательные core-компоненты
src/utils/    - вспомогательные интерфейсы
examples/     - примеры использования
```

## Ограничения

- Сервер ориентирован на Linux из-за использования `epoll`.
- Реализация HTTP намеренно минималистична.
- Соединение закрывается после отправки ответа.
