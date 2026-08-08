#include "core/connection.hpp"
#include "http/http.hpp"
#include "http/parser.hpp"

#include <gtest/gtest.h>

#include <any>
#include <fcntl.h>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <sys/socket.h>
#include <unistd.h>

namespace {
    class TestConnection {
    private:
        int _peer = -1;
        std::unique_ptr<TuWeb::Core::Connection> _connection;

    public:
        TestConnection() {
            int sockets[2] = {-1, -1};
            if (::socketpair(AF_UNIX, SOCK_STREAM, 0, sockets) == -1) {
                throw std::runtime_error("socketpair failed");
            }

            _peer = sockets[0];
            if (::fcntl(sockets[1], F_SETFL, O_NONBLOCK) == -1) {
                ::close(_peer);
                ::close(sockets[1]);
                throw std::runtime_error("fcntl failed");
            }
            _connection = std::make_unique<TuWeb::Core::Connection>(0);
            if (_connection->open(sockets[1]) == -1) {
                ::close(_peer);
                _peer = -1;
                ::close(sockets[1]);
                throw std::runtime_error("connection open failed");
            }
        }

        TestConnection(const TestConnection&) = delete;
        TestConnection& operator=(const TestConnection&) = delete;

        TuWeb::Core::Connection* get() noexcept {
            return _connection.get();
        }

        void feed(std::string_view data) {
            const ssize_t written = ::write(_peer, data.data(), data.size());
            if (written != static_cast<ssize_t>(data.size())) {
                throw std::runtime_error("socket write failed");
            }
            if (_connection->read() != 1) {
                throw std::runtime_error("connection read failed");
            }
        }

        ~TestConnection() {
            if (_peer != -1) {
                ::close(_peer);
            }
        }
    };

    const TuWeb::Http::Request& request_state(TestConnection& connection) {
        const auto* request = std::any_cast<TuWeb::Http::Request>(
            &connection.get()->get_context()
        );
        if (request == nullptr) {
            throw std::runtime_error("request context is missing");
        }
        return *request;
    }
}

TEST(HttpParser, ParsesRequestSequentiallyAcrossReads) {
    TuWeb::Http::Parser parser;
    TestConnection connection;

    connection.feed("PO");
    EXPECT_EQ(parser.parse(connection.get()), 0);
    EXPECT_EQ(request_state(connection).pstatus, TuWeb::Http::ParseStatus::Method);

    connection.feed("ST ");
    EXPECT_EQ(parser.parse(connection.get()), 0);
    EXPECT_EQ(request_state(connection).pstatus, TuWeb::Http::ParseStatus::Path);

    connection.feed("/echo?name=kirill ");
    EXPECT_EQ(parser.parse(connection.get()), 0);
    EXPECT_EQ(request_state(connection).pstatus, TuWeb::Http::ParseStatus::Version);

    connection.feed("HTTP/1.1\r\n");
    EXPECT_EQ(parser.parse(connection.get()), 0);
    EXPECT_EQ(request_state(connection).pstatus, TuWeb::Http::ParseStatus::Headers);

    connection.feed("Host: localhost\r\nContent-Length: 5\r\n\r\nhe");
    EXPECT_EQ(parser.parse(connection.get()), 0);
    EXPECT_EQ(request_state(connection).pstatus, TuWeb::Http::ParseStatus::Body);

    connection.feed("llo");
    EXPECT_EQ(parser.parse(connection.get()), 1);
    EXPECT_EQ(request_state(connection).pstatus, TuWeb::Http::ParseStatus::Ready);

    auto context = parser.get_context(connection.get());
    ASSERT_TRUE(context.has_value());
    EXPECT_EQ(context->get_method(), TuWeb::Http::Method::POST);
    EXPECT_EQ(context->get_path(), "/echo");
    EXPECT_EQ(context->get_query("name"), "kirill");
    EXPECT_EQ(context->get_header("Host"), "localhost");
    EXPECT_EQ(context->get_payload(), "hello");
}

TEST(HttpParser, ParsesRequestWithoutBody) {
    TuWeb::Http::Parser parser;
    TestConnection connection;
    connection.feed("GET /health HTTP/1.0\r\nHost: localhost\r\n\r\n");

    EXPECT_EQ(parser.parse(connection.get()), 1);
    auto context = parser.get_context(connection.get());

    ASSERT_TRUE(context.has_value());
    EXPECT_EQ(context->get_method(), TuWeb::Http::Method::GET);
    EXPECT_EQ(context->get_path(), "/health");
    EXPECT_TRUE(context->get_payload().empty());
}

TEST(HttpParser, LeavesNextRequestInInputBuffer) {
    TuWeb::Http::Parser parser;
    TestConnection connection;
    connection.feed(
        "POST /echo HTTP/1.1\r\nContent-Length: 5\r\n\r\nhello"
        "GET /next HTTP/1.1\r\nHost: localhost\r\n\r\n"
    );

    EXPECT_EQ(parser.parse(connection.get()), 1);
    auto first = parser.get_context(connection.get());
    ASSERT_TRUE(first.has_value());
    EXPECT_EQ(first->get_payload(), "hello");

    EXPECT_EQ(parser.parse(connection.get()), 1);
    auto second = parser.get_context(connection.get());
    ASSERT_TRUE(second.has_value());
    EXPECT_EQ(second->get_path(), "/next");
}

TEST(HttpParser, ReportsMalformedRequestLine) {
    TuWeb::Http::Parser parser;
    TestConnection connection;
    connection.feed("BAD\r\n\r\n");

    EXPECT_EQ(parser.parse(connection.get()), -1);
}

TEST(HttpParser, ReportsInvalidContentLength) {
    TuWeb::Http::Parser parser;
    TestConnection connection;
    connection.feed(
        "POST /echo HTTP/1.1\r\n"
        "Content-Length: five\r\n"
        "\r\n"
    );

    EXPECT_EQ(parser.parse(connection.get()), -1);
}

TEST(HttpParser, DoesNotExposeIncompleteContext) {
    TuWeb::Http::Parser parser;
    TestConnection connection;
    connection.feed("GET / HTTP/1.1\r\nHost:");

    EXPECT_EQ(parser.parse(connection.get()), 0);
    EXPECT_FALSE(parser.get_context(connection.get()).has_value());
}
