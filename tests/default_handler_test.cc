#include <gtest/gtest.h>
#include "DefaultHandler.h"
#include <boost/beast/http.hpp>

namespace http = boost::beast::http;

class DefaultHandlerFixture : public ::testing::Test
{
protected:
    DefaultHandler handler;

    // HTTP request reused by all tests
    http::request<http::string_body> request;
    void SetUp() override
    {
        request.method(http::verb::get);
        request.target("/nonexistent");
        request.version(11);
        request.set(http::field::host, "localhost");
        request.prepare_payload();
    }
};

// used gpt to refactor these tests
// Checks that the handler returns 404 Not Found
TEST_F(DefaultHandlerFixture, Returns404NotFound)
{
    std::unique_ptr<http::response<http::string_body>> response = handler.handle_request(request);
    EXPECT_EQ(response->result(), http::status::not_found);
}

// Checks that the response body is "404 Not Found"
TEST_F(DefaultHandlerFixture, BodyIs404NotFound)
{
    std::unique_ptr<http::response<http::string_body>> response = handler.handle_request(request);
    EXPECT_EQ(response->body(), "404 Not Found");
}

// Checks that Content-Type is text/plain
TEST_F(DefaultHandlerFixture, ContentTypeIsTextPlain)
{
    std::unique_ptr<http::response<http::string_body>> response = handler.handle_request(request);
    ASSERT_TRUE(response->find(http::field::content_type) != response->end());
    EXPECT_EQ((*response)[http::field::content_type], "text/plain");
}

// Checks that Content-Length matches the body size
TEST_F(DefaultHandlerFixture, ContentLengthMatchesBody)
{
    std::unique_ptr<http::response<http::string_body>> response = handler.handle_request(request);
    ASSERT_TRUE(response->find(http::field::content_length) != response->end());

    std::size_t len_header = std::stoull(std::string((*response)[http::field::content_length]));
    EXPECT_EQ(len_header, response->body().size());
}

// Checks that the response version matches the request version
TEST_F(DefaultHandlerFixture, ResponseVersionMatchesRequest)
{
    std::unique_ptr<http::response<http::string_body>> response = handler.handle_request(request);
    EXPECT_EQ(response->version(), request.version());
}

// Checks that the handler always returns the same 404 response regardless of input
TEST_F(DefaultHandlerFixture, AlwaysReturnsSameResponse)
{
    // Create a modified request with arbitrary headers and body
    request.method(http::verb::post);
    request.target("/weird/path");
    request.set(http::field::user_agent, "CustomClient/1.0");
    request.body() = "Some random body";
    request.prepare_payload();

    std::unique_ptr<http::response<http::string_body>> response = handler.handle_request(request);

    // Should still be a plain 404
    EXPECT_EQ(response->result(), http::status::not_found);
    EXPECT_EQ(response->body(), "404 Not Found");
    EXPECT_EQ((*response)[http::field::content_type], "text/plain");
}
