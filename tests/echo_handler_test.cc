#include <gtest/gtest.h>
#include "EchoHandler.h"
#include <boost/beast/http.hpp>

namespace http = boost::beast::http;

class EchoHandlerFixture : public ::testing::Test {
protected:
    EchoHandler handler;

    // HTTP request that all tests can reuse
    http::request<http::string_body> request;
    void SetUp() {
        request.method(http::verb::get);
        request.target("http://test.com/echo");
        request.version(11); 
        request.set(http::field::host, "localhost");
        request.set(http::field::user_agent, "tester");
        request.body() = "foo bar";
        request.prepare_payload();
    }
};

// Tests that Echo Handler's response contains original request
// used gpt to refactor tests
TEST_F(EchoHandlerFixture, BodyContainsOriginalRequest) {
    std::unique_ptr<http::response<http::string_body>> response = handler.handle_request(request);
    std::string body = response->body();
    EXPECT_NE(body.find("GET http://test.com/echo HTTP/1.1"), std::string::npos);
    EXPECT_NE(body.find("Host: localhost"), std::string::npos);
    EXPECT_NE(body.find("tester"), std::string::npos);
    EXPECT_NE(body.find("foo bar"), std::string::npos);
}

// Checks if Echo Handler returns 200 OK response 
TEST_F(EchoHandlerFixture, Returns200OK) {
    std::unique_ptr<http::response<http::string_body>> response = handler.handle_request(request);
    EXPECT_EQ(response->result(), http::status::ok);
}

// Checks if content length mathes the body size 
TEST_F(EchoHandlerFixture, ContentLengthMatchesBody) {
    std::unique_ptr<http::response<http::string_body>> response = handler.handle_request(request);
    ASSERT_TRUE(response->find(http::field::content_length) != response->end());

    std::size_t len_header = std::stoull(std::string((*response)[http::field::content_length]));
    EXPECT_EQ(len_header, response->body().size());
}

// Check if content-type is text/plain
TEST_F(EchoHandlerFixture, ContentTypeIsTextPlain) {
    std::unique_ptr<http::response<http::string_body>> response = handler.handle_request(request);
    ASSERT_TRUE(response->find(http::field::content_type) != response->end());
    EXPECT_EQ((*response)[http::field::content_type], "text/plain");
}

// Checks if handler echo multiple headers
TEST_F(EchoHandlerFixture, EchoesArbitraryHeaders) {
    request.set(http::field::accept, "text/html");
    request.set(http::field::cache_control, "no-cache");
    request.prepare_payload();

    std::unique_ptr<http::response<http::string_body>> response = handler.handle_request(request);
    std::string body = response->body();

    EXPECT_NE(body.find("Accept: text/html"), std::string::npos);
    EXPECT_NE(body.find("Cache-Control: no-cache"), std::string::npos);
}
