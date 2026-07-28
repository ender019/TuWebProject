# TuWeb

TuWeb - учебный многопоточный HTTP-сервер на C++17 для Linux. Сервер
использует неблокирующие сокеты и `epoll`, передаёт готовые запросы в пул
потоков и поддерживает маршруты, path-параметры, группы и middleware.

## Возможности

- неблокирующий приём соединений и чтение сокетов через `epoll`;
- обработка готовых HTTP-запросов в `ThreadPool`;
- определение полного запроса с учётом `Content-Length`;
- разбор HTTP-метода, пути, query-параметров, заголовков и тела;
- маршрутизация по HTTP-методу и пути;
- path-параметры вида `{id}`;
- вложенные группы маршрутов через `Http::RouterGroup`;
- middleware-цепочки через `std::function`;
- отдельные данные запроса и ответа в `Http::Context`;
- завершение сервера по `SIGINT`.

## Требования

- Linux с поддержкой `epoll`;
- CMake 3.14 или новее;
- компилятор с поддержкой C++17;
- GoogleTest для сборки тестов.

## Сборка

По умолчанию собираются библиотека `tuweb` и примеры:

```bash
cmake -S . -B build
cmake --build build
```

Параметры CMake:

| Параметр | По умолчанию | Назначение |
|---|---:|---|
| `BUILD_EXAMPLES` | `ON` | Собирать приложения из `examples/` |
| `BUILD_TESTS` | `OFF` | Собирать тесты GoogleTest |
| `ENABLE_ASAN` | `OFF` | Включить AddressSanitizer |

Сборка только библиотеки:

```bash
cmake -S . -B build -DBUILD_EXAMPLES=OFF
cmake --build build
```

Сборка с AddressSanitizer:

```bash
cmake -S . -B build-asan -DENABLE_ASAN=ON
cmake --build build-asan
```

## Быстрый старт

```cpp
#include "server/server.hpp"

namespace {
    void index(TuWeb::Http::Context& context) {
        context.set_status(TuWeb::Http::StatusCode::OK);
        context.set_header("Content-Type", "text/plain");
        context.set_body("Hello from TuWeb");
    }
}

int main() {
    TuWeb::Server server{};
    auto& router = server.setup_routing();

    router.add_handler(TuWeb::Http::Method::GET, "/", index);

    return server.run();
}
```

По умолчанию сервер слушает порт `8080`. Маршруты регистрируются до вызова
`Server::run()`.

Проверка:

```bash
curl -i http://127.0.0.1:8080/
```

## Конфигурация сервера

`Server::SConfig` содержит порт, уровень журналирования и конфигурацию пула
потоков:

```cpp
const TuWeb::Server::SConfig config{
    "0.0.0.0",
    8080,
    TuWeb::Core::LogLevel::Info,
    {
        4,
        TuWeb::Core::LogLevel::Info
    }
};

TuWeb::Server server(config);
```

Если `thread_amount` равен `0`, размер пула определяется через
`std::thread::hardware_concurrency()`. Значение больше числа аппаратных
потоков ограничивается этим числом.

Поле `host` пока зарезервировано: текущий `Consumer` привязывает listener к
`INADDR_ANY`. Фактически из адреса сервера применяется только `port`.

## Роутинг

Обработчик маршрута имеет тип:

```cpp
using Handler = std::function<void(TuWeb::Http::Context&)>;
```

Простой маршрут и маршрут с параметром:

```cpp
void users(TuWeb::Http::Context& context) {
    context.set_body("Users");
}

void user_by_id(TuWeb::Http::Context& context) {
    context.set_header("Content-Type", "text/plain");
    context.set_body(
        "User id: " + std::string(context.get_param("id"))
    );
}

router.add_handler(TuWeb::Http::Method::GET, "/users", users);
router.add_handler(
    TuWeb::Http::Method::GET,
    "/users/{id}",
    user_by_id
);
```

Проверка:

```bash
curl -i http://127.0.0.1:8080/users
curl -i http://127.0.0.1:8080/users/42
```

Поддерживаются методы `GET`, `POST`, `PUT`, `DELETE`, `HEAD`, `OPTIONS`,
`PATCH`, `CONNECT` и `TRACE`.

Для неизвестного пути роутер формирует `404 Not Found`. Если путь существует,
но для него не зарегистрирован запрошенный метод, возвращается
`405 Method Not Allowed`. Исключение из обработчика преобразуется в
`500 Internal Server Error`.

## Группы маршрутов

Группы добавляют общий префикс и могут быть вложенными:

```cpp
auto api = router.group("/api");
auto users = api.group("/users");

users.add_handler(TuWeb::Http::Method::GET, "/", users_index);

auto user = users.group("/{user_id}");
user.add_handler(TuWeb::Http::Method::GET, "/", user_profile);
user.add_handler(
    TuWeb::Http::Method::GET,
    "/posts/{post_id}",
    user_post
);
```

Для запроса `/api/users/42/posts/7` параметры доступны через:

```cpp
context.get_param("user_id");
context.get_param("post_id");
```

Имена параметров в одном маршруте должны быть уникальными. На одном уровне
дерева нельзя зарегистрировать конфликтующие параметрические ветки, например
`{id}` и `{name}`.

## Middleware

`Http::Middleware` принимает следующий обработчик и возвращает обёрнутый:

```cpp
TuWeb::Http::Middleware require_token(std::string token) {
    return [token = std::move(token)](TuWeb::Http::Handler next) {
        return [token, next = std::move(next)](
            TuWeb::Http::Context& context
        ) {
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
api.add_handler(
    TuWeb::Http::Method::GET,
    "/private",
    private_endpoint
);
```

Проверка:

```bash
curl -i \
    -H 'X-Auth-Token: secret' \
    http://127.0.0.1:8080/api/private
```

Middleware применяется к маршрутам, зарегистрированным после
`add_middleware()`, и наследуется вложенными группами. Список middleware
сохраняется вместе с маршрутом, а цепочка строится при обработке запроса.

При добавлении middleware `A`, затем `B` порядок выполнения будет:

```text
B -> A -> handler
```

Обработчики вызываются рабочими потоками, поэтому доступ к общему изменяемому
состоянию должен быть синхронизирован.

## Http::Context

Данные запроса:

| Метод | Значение |
|---|---|
| `get_method()` | HTTP-метод |
| `get_path()` | Путь без query-строки |
| `get_header(name)` | Заголовок запроса |
| `get_query(name)` | Query-параметр |
| `get_param(name)` | Path-параметр маршрута |
| `get_payload()` | Тело запроса |

Ответ формируется методами:

```cpp
context.set_status(TuWeb::Http::StatusCode::OK);
context.set_header("Content-Type", "text/plain");
context.set_body("response body");
```

Заголовки запроса и ответа хранятся отдельно. При сериализации сервер
самостоятельно вычисляет `Content-Length`. Если обработчик не установил
`Connection`, добавляется `Connection: close`.

## Тело запроса

Тело запроса читается по значению `Content-Length`:

```cpp
void echo_body(TuWeb::Http::Context& context) {
    const std::string body(context.get_payload());

    context.set_status(TuWeb::Http::StatusCode::OK);
    context.set_header("Content-Type", "text/plain");
    context.set_body(
        "Body size: " + std::to_string(body.size()) +
        "\nBody: " + body
    );
}

router.add_handler(
    TuWeb::Http::Method::POST,
    "/echo",
    echo_body
);
```

Проверка:

```bash
curl -i \
    -X POST \
    -H 'Content-Type: text/plain' \
    --data 'hello body' \
    http://127.0.0.1:8080/echo
```

Имена HTTP-заголовков сравниваются без учёта регистра, поэтому
`Content-Length` и `content-length` обрабатываются одинаково. В payload
попадает ровно указанное количество байтов.

## HTTP-парсер

Парсер предоставляет два основных метода:

```cpp
int check(std::string_view buffer) const noexcept;

std::variant<TuWeb::Http::Request, std::string>
parse(std::string_view buffer) const noexcept;
```

`check()` возвращает:

| Значение | Результат |
|---:|---|
| `1` | в буфере есть полный запрос |
| `0` | необходимо дочитать данные |
| `-1` | запрос некорректен |

`parse()` возвращает `Http::Request` либо строку с описанием ошибки. Парсер
учитывает `Content-Length` и не включает следующие байты буфера в тело
текущего запроса.

## Жизненный цикл соединения

`Consumer` принимает клиентские сокеты и следит за ними через `epoll` в
edge-triggered режиме. После полного чтения запроса сервер передаёт его
обработку в `ThreadPool`, затем переключает сокет на запись ответа.

После завершения записи соединение закрывается. Keep-alive и HTTP pipelining
в текущей версии не поддерживаются.

При `SIGINT` системный вызов `epoll_wait()` прерывается, главный цикл
завершается и сервер останавливает рабочие потоки.

## Примеры

После сборки исполняемые файлы находятся в `build/examples/`:

| Бинарник | Содержимое |
|---|---|
| `routing` | Обычный маршрут и маршрут с path-параметром |
| `route_group` | Вложенные группы маршрутов |
| `middleware` | Публичный и защищённый маршруты |
| `request_body` | Чтение тела POST-запроса |

Запуск:

```bash
./build/examples/routing
./build/examples/route_group
./build/examples/middleware
./build/examples/request_body
```

Все примеры используют порт `8080`, поэтому их следует запускать по одному.

## Тесты

Для тестов требуется установленный GoogleTest с CMake-конфигурацией:

```bash
cmake -S . -B build-tests \
    -DBUILD_TESTS=ON \
    -DBUILD_EXAMPLES=OFF
cmake --build build-tests
ctest --test-dir build-tests --output-on-failure
```

Текущий набор содержит тесты HTTP-парсера и маршрутизатора.

## Структура проекта

```text
src/core/       - Consumer, LinkSocket, ThreadPool и интерфейсы логирования
src/http/       - HTTP-типы, Parser, Context и Router
src/server/     - объединение сетевого слоя, парсера и маршрутизатора
src/utils/      - реализация консольного логирования
examples/       - запускаемые примеры
tests/          - тесты GoogleTest
```

## Ограничения текущей версии

- сервер работает только на Linux;
- реализация ориентирована на HTTP/1.0 и HTTP/1.1;
- CMake включает C++17, но текущий код использует designated initializers из
  C++20; GCC собирает их как расширение с предупреждениями, а строгий
  C++17-компилятор может отклонить код;
- chunked transfer encoding, TLS и WebSocket не реализованы;
- тело запроса поддерживается только через `Content-Length`;
- keep-alive и HTTP pipelining не поддерживаются;
- поле `SConfig::host` пока не применяется;
- query-параметры не проходят URL-декодирование;
- маршруты нельзя изменять параллельно с обработкой запросов;
- обработчики и middleware должны синхронизировать общее изменяемое состояние.
