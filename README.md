# TuWeb

TuWeb - учебный многопоточный HTTP-сервер на C++17 для Linux. Проект
реализует неблокирующую работу с сокетами через `epoll`, последовательный
разбор HTTP-запросов, маршрутизацию и middleware.

## Возможности

- неблокирующий TCP-сервер на `epoll` в edge-triggered режиме;
- распределение соединений между рабочими `EventLoop`;
- последовательный разбор HTTP/1.0 и HTTP/1.1 между несколькими чтениями;
- чтение тела запроса по заголовку `Content-Length`;
- сохранение следующего запроса, уже находящегося во входном буфере;
- маршрутизация по HTTP-методу и пути;
- path-параметры вида `{id}` и query-параметры;
- вложенные группы маршрутов через `Http::RouterGroup`;
- middleware-цепочки через `std::function`;
- раздельные заголовки запроса и ответа в `Http::Context`;
- ограничение числа одновременно открытых клиентских соединений;
- штатная остановка рабочих циклов по `SIGINT` и `SIGTERM`;
- общий семафорный `eventfd` для остановки всех рабочих циклов без создания
  отдельного дескриптора на поток.

## Требования

- Linux с поддержкой `epoll`, `eventfd` и `signalfd`;
- CMake 3.14 или новее;
- компилятор с поддержкой C++17;
- GoogleTest для сборки тестов;
- `wrk` только для запуска нагрузочного скрипта.

## Сборка

По умолчанию собираются библиотека `tuweb` и примеры:

```bash
cmake -S . -B build
cmake --build build
```

Доступные параметры CMake:

| Параметр | По умолчанию | Назначение |
|---|---:|---|
| `BUILD_EXAMPLES` | `ON` | Собирать приложения из `examples/` |
| `BUILD_TESTS` | `OFF` | Собирать тесты GoogleTest |
| `ENABLE_ASAN` | `OFF` | Включить AddressSanitizer |

Для проверки производительности используйте отдельную Release-сборку без
санитайзера:

```bash
cmake -S . -B build-release \
    -DCMAKE_BUILD_TYPE=Release \
    -DENABLE_ASAN=OFF \
    -DBUILD_TESTS=OFF
cmake --build build-release -j
```

Сборки без `CMAKE_BUILD_TYPE=Release` обычно не содержат оптимизаций. ASAN
добавляет проверки памяти, увеличивает стоимость аллокаций и резервирует большое
виртуальное адресное пространство для shadow memory. Поэтому RPS, RSS и VSZ
ASAN-процесса нельзя сравнивать с Release-сборкой.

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

Сервер по умолчанию слушает порт `8080`. Маршруты следует регистрировать до
вызова `Server::run()`.

## Конфигурация сервера

`Server::SConfig` задаёт основные ограничения и параметры выполнения:

| Поле | Значение по умолчанию | Назначение |
|---|---:|---|
| `host` | `0.0.0.0` | Адрес сервера; пока не используется слушателем |
| `port` | `8080` | TCP-порт |
| `connection_limit` | `1024` | Максимум одновременно открытых клиентских соединений |
| `log` | `LogLevel::Info` | Минимальный уровень сообщений сервера |
| `thread_config.thread_amount` | `0` | Число рабочих `EventLoop`; `0` выбирает число аппаратных потоков |
| `thread_config.log` | `LogLevel::Info` | Минимальный уровень сообщений рабочего пула |

Значение `0` заменяется результатом `std::thread::hardware_concurrency()`.
Явно заданное число рабочих потоков ограничивается числом аппаратных потоков,
которое сообщает стандартная библиотека.

```cpp
TuWeb::Server::SConfig config{
    "0.0.0.0",
    8080,
    4096,
    TuWeb::Core::LogLevel::Warn,
    {12, TuWeb::Core::LogLevel::Warn}
};

TuWeb::Server server(config);
```

## Архитектура обработки запроса

```text
socket -> Listner(epoll) -> ConnectionManager -> WorkerPool
                                                |
                                                v
                                        EventLoop(epoll)
                                                |
                                                v
                         Parser -> Router -> middleware -> Handler
                                                |
                                                v
                              Context -> Parser::build -> socket
```

- `Listner` принимает неблокирующие сокеты и временно прекращает `accept4`,
  когда `ConnectionManager` достигает лимита.
- `ConnectionManager` лениво создаёт объекты `Connection` и повторно использует
  освободившиеся слоты.
- `WorkerPool` распределяет пакет принятых соединений между рабочими
  `EventLoop`.
- Каждый `EventLoop` владеет своим `epoll`, читает готовые сокеты и запускает
  обработку HTTP-запроса.
- `Parser` сохраняет промежуточный этап разбора в соединении, поэтому запрос
  можно получить несколькими чтениями.
- `Router` выбирает обработчик, выполняет заранее построенную middleware-цепочку,
  после чего `Parser::build` сериализует ответ.

Число служебных дескрипторов не растёт вместе с числом соединений или
запросов. Помимо клиентских сокетов используются слушающий сокет, `signalfd`,
два `eventfd`, один `epoll` слушателя и по одному `epoll` на рабочий цикл.

## Роутинг

Обработчик имеет тип `std::function<void(Http::Context&)>`. Маршрут задаётся
HTTP-методом и путём:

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

router.add_handler(
    TuWeb::Http::Method::GET,
    "/users/{id}",
    user_by_id
);
```

Проверка:

```bash
curl -i http://127.0.0.1:8080/users/42
```

Поддерживаются методы `GET`, `POST`, `PUT`, `DELETE`, `HEAD`, `OPTIONS`,
`PATCH`, `CONNECT` и `TRACE`.

## Группы маршрутов

Группы добавляют общий префикс и позволяют наследовать middleware:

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

Для запроса `/api/users/42/posts/7` обработчик получает параметры через:

```cpp
context.get_param("user_id");
context.get_param("post_id");
```

Имена параметров в одном маршруте должны быть уникальными. Конфликтующие
параметрические ветки, например `{id}` и `{name}` на одном уровне, запрещены.

## Middleware

`Http::Middleware` принимает следующий `Handler` и возвращает обёрнутый
`Handler`:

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

Middleware применяется только к маршрутам, зарегистрированным после вызова
`add_middleware()`, и наследуется вложенными группами. Цепочка строится один
раз при регистрации маршрута. При добавлении `A`, затем `B` порядок вызова
будет `B -> A -> handler`.

Сохранённые обработчики могут одновременно вызываться разными рабочими
потоками. Изменяемое состояние, захваченное обработчиком или middleware,
должно быть потокобезопасным.

## Http::Context

Данные запроса доступны через:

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

Входящие и исходящие заголовки хранятся раздельно. `Content-Length` и
`Connection` формируются парсером при сериализации ответа.

## Тело запроса

Тело читается после заголовков и ограничивается значением `Content-Length`:

```cpp
void echo_body(TuWeb::Http::Context& context) {
    context.set_status(TuWeb::Http::StatusCode::OK);
    context.set_header("Content-Type", "text/plain");
    context.set_body(std::string(context.get_payload()));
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

## Последовательный разбор

`Http::Parser::parse(Core::Connection*)` продолжает разбор с этапа,
сохранённого в `Request::pstatus`:

```text
Method -> Path -> Version -> Headers -> Body -> Ready
```

Возвращаемые значения:

| Значение | Результат |
|---:|---|
| `1` | запрос полностью разобран |
| `0` | нужны дополнительные данные |
| `-1` | запрос некорректен |

После статуса `Ready` метод `Parser::get_context()` переносит разобранный
`Request` в `Http::Context`. Байты после текущего запроса остаются во входном
буфере соединения.

## Соединения и остановка

Соединение повторно используется, если запрос не содержит явного заголовка:

```text
Connection: close
```

Это текущее поведение распространяется как на HTTP/1.1, так и на HTTP/1.0.
После полной отправки ответа соединение возвращается в режим чтения. Если во
входном буфере уже находится следующий запрос, его байты сохраняются для
последующего разбора в том же соединении.

`ConnectionManager` создаёт объекты соединений по мере роста нагрузки и хранит
их для повторного использования до завершения сервера. Каждый объект содержит
два кольцевых буфера с начальной ёмкостью 8192 байта. Поэтому память после
пикового числа соединений может оставаться зарезервированной, даже когда часть
клиентов отключилась.

При `SIGINT` или `SIGTERM` слушатель получает сигнал через `signalfd`, после
чего сервер вызывает остановку пула. Все `EventLoop` используют один общий
`eventfd` в режиме `EFD_SEMAPHORE`: пул записывает число рабочих потоков, а
каждый цикл забирает один токен и выходит из `epoll_wait` до объединения
потоков.

## Логирование

Доступны уровни `Trace`, `Debug`, `Info`, `Warn` и `Error`. Настроенный уровень
является минимальным: при `Info` сообщения `Trace` и `Debug` отбрасываются.
Форматирующий интерфейс `Core::ITLogger` проверяет уровень до создания
`std::ostringstream`, поэтому отключённые сообщения не форматируются.

Аргументы функции в C++ вычисляются до входа в метод логера. Следовательно,
дорогой вызов, переданный аргументом отключённого сообщения, всё равно будет
выполнен. В горячем пути следует передавать дешёвые значения либо использовать
предварительную проверку уровня внутри реализации компонента.

## Примеры

После сборки исполняемые файлы находятся в `build/examples/`:

| Бинарник | Содержимое |
|---|---|
| `routing` | Обычный маршрут и маршрут с path-параметром |
| `route_group` | Вложенные группы маршрутов |
| `middleware` | Публичный и защищённый middleware маршрут |
| `request_body` | Чтение и возврат тела POST-запроса |
| `endpoints` | Набор маршрутов для функциональной и нагрузочной проверки |

Запуск:

```bash
./build/examples/routing
./build/examples/route_group
./build/examples/middleware
./build/examples/request_body
./build/examples/endpoints
```

Все примеры используют порт `8080`, поэтому их следует запускать по одному.

Маршруты примера `endpoints`:

| Метод | Путь | Поведение |
|---|---|---|
| `GET` | `/get` | Ответ без тела запроса |
| `POST` | `/submit` | Читает тело и отвечает `204 No Content` |
| `POST` | `/echo` | Возвращает тело запроса |
| `POST` | `/middleware/echo` | Возвращает тело через middleware |

## Тесты

Для тестов требуется установленный GoogleTest с CMake-конфигурацией:

```bash
cmake -S . -B build-tests \
    -DBUILD_TESTS=ON \
    -DBUILD_EXAMPLES=OFF
cmake --build build-tests
ctest --test-dir build-tests --output-on-failure
```

Тестами покрыты последовательный HTTP-парсер, маршрутизатор, `RingBuffer`,
отсечение отключённых сообщений логера, остановка `EventLoop` и `WorkerPool`.

## Нагрузочное тестирование

Скрипт `scripts/load_test.sh` запускает `wrk` для выбранных endpoint. Сервер
скриптом не запускается, а несколько тестов выполняются последовательно.

Для измерения производительности сначала запустите Release-версию примера:

```bash
./build-release/examples/endpoints
```

В другом терминале:

```bash
./scripts/load_test.sh
```

Без аргументов скрипт предложит один из четырёх маршрутов `endpoints` либо ввод
собственного HTTP-метода и URL. Номера маршрутов можно передать аргументами:

```bash
./scripts/load_test.sh 1 2 3 4 1
```

| Номер | Запрос |
|---:|---|
| `1` | `GET /get` |
| `2` | `POST /submit` |
| `3` | `POST /echo` |
| `4` | `POST /middleware/echo` |

Также поддерживаются путь, полный URL и форма `METHOD:/path`:

```bash
./scripts/load_test.sh /get POST:/echo
./scripts/load_test.sh GET:http://127.0.0.1:9000/health
```

Параметры нагрузки задаются переменными окружения:

```bash
THREADS=8 \
CONNECTIONS=200 \
DURATION=30s \
REQUEST_BODY='benchmark payload' \
./scripts/load_test.sh
```

Другой адрес сервера:

```bash
BASE_URL=http://127.0.0.1:9000 ./scripts/load_test.sh
```

Для POST скрипт использует Lua-сценарий `wrk`, который задаёт тело и проверяет
HTTP-статусы. GET запускается без Lua-сценария. Поэтому прямое сравнение GET и
POST включает не только серверную обработку, но и разную нагрузку на клиент
`wrk`. Для точного сравнения двух серверных путей используйте одинаковый Lua-
сценарий и одинаковые заголовки запроса.

## Структура проекта

```text
src/core/       - соединения, listener, event loop и пулы потоков
src/http/       - HTTP-типы, parser, context и router
src/server/     - объединение сетевого слоя, parser и router
src/utils/      - логирование, RingBuffer и вспомогательные интерфейсы
examples/       - запускаемые примеры
tests/          - тесты GoogleTest
scripts/        - вспомогательные скрипты
```

## Ограничения текущей версии

- поддерживаются только HTTP/1.0 и HTTP/1.1;
- chunked transfer encoding, TLS и WebSocket не реализованы;
- тело запроса поддерживается только через `Content-Length`;
- размер request line, заголовков и тела запроса пока не ограничен отдельной
  настройкой;
- правила keep-alive не различают HTTP/1.0 и HTTP/1.1: соединение закрывается
  только при `Connection: close`;
- поле `SConfig::host` пока не используется: listener привязывается к
  `INADDR_ANY`;
- если `std::thread::hardware_concurrency()` вернёт `0`, автоматический выбор
  количества рабочих потоков также даст `0`;
- маршруты нельзя изменять параллельно с обработкой запросов;
- обработчики и middleware должны быть потокобезопасными.
