#include "http/http.hpp"
#include "http/parser.hpp"

#include <gtest/gtest.h>

#include <string>
#include <string_view>
#include <variant>

namespace {
    const TuWeb::Http::Request& expect_request(
            const std::variant<TuWeb::Http::Request, std::string>& result
    ) {
        const auto* request = std::get_if<TuWeb::Http::Request>(&result);
        EXPECT_NE(request, nullptr);
        return *request;
    }

    const std::string& expect_error(
            const std::variant<TuWeb::Http::Request, std::string>& result
    ) {
        const auto* error = std::get_if<std::string>(&result);
        EXPECT_NE(error, nullptr);
        return *error;
    }
}

TEST(HttpParser, CheckReturnsReadyForCompleteRequestWithoutBody) {
    TuWeb::Http::Parser parser;

    EXPECT_EQ(parser.check("GET / HTTP/1.1\r\nHost: localhost\r\n\r\n"), 1);
}

TEST(HttpParser, CheckReturnsIncompleteUntilBodyIsRead) {
    TuWeb::Http::Parser parser;

    EXPECT_EQ(
        parser.check(
            "POST /echo HTTP/1.1\r\n"
            "Host: localhost\r\n"
            "Content-Length: 5\r\n"
            "\r\n"
            "abc"
        ),
        0
    );
}

TEST(HttpParser, CheckReturnsErrorForInvalidRequestLine) {
    TuWeb::Http::Parser parser;

    EXPECT_EQ(parser.check("BAD\r\n\r\n"), -1);
}

TEST(HttpParser, CheckReturnsErrorForInvalidContentLength) {
    TuWeb::Http::Parser parser;

    EXPECT_EQ(
        parser.check(
            "POST /echo HTTP/1.1\r\n"
            "Content-Length: five\r\n"
            "\r\n"
        ),
        -1
    );
}

TEST(HttpParser, ParseReadsMethodPathQueryHeadersAndPayload) {
    TuWeb::Http::Parser parser;

    const auto result = parser.parse(
        "POST /echo?name=kirill&empty HTTP/1.1\r\n"
        "Host: localhost\r\n"
        "Content-Type: text/plain\r\n"
        "Content-Length: 5\r\n"
        "\r\n"
        "hello"
    );

    const TuWeb::Http::Request& request = expect_request(result);
    EXPECT_EQ(request.method, TuWeb::Http::Method::POST);
    EXPECT_EQ(request.path, "/echo");
    EXPECT_EQ(request.version, "HTTP/1.1");
    EXPECT_EQ(request.queries.at("name"), "kirill");
    EXPECT_EQ(request.queries.at("empty"), "");
    EXPECT_EQ(request.headers.at("Host"), "localhost");
    EXPECT_EQ(request.headers.at("Content-Type"), "text/plain");
    EXPECT_EQ(request.payload, "hello");
}

TEST(HttpParser, ParseReturnsErrorForIncompleteRequest) {
    TuWeb::Http::Parser parser;

    const auto result = parser.parse("GET / HTTP/1.1\r\nHost: localhost\r\n");

    EXPECT_EQ(expect_error(result), "HTTP request is incomplete");
}

TEST(HttpParser, ParseReturnsErrorForMalformedRequest) {
    TuWeb::Http::Parser parser;

    const auto result = parser.parse("BAD\r\n\r\n");

    EXPECT_EQ(expect_error(result), "invalid HTTP request");
}

TEST(HttpParser, ParseDoesNotIncludeTrailingBytesInPayload) {
    TuWeb::Http::Parser parser;

    const auto result = parser.parse(
        "POST /echo HTTP/1.1\r\n"
        "Host: localhost\r\n"
        "Content-Length: 5\r\n"
        "\r\n"
        "hello"
        "GET /next HTTP/1.1\r\nHost: localhost\r\n\r\n"
    );

    const TuWeb::Http::Request& request = expect_request(result);
    EXPECT_EQ(request.payload, "hello");
}
