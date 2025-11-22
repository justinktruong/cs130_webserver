#include <gtest/gtest.h>
#include "HealthHandler.h"
#include <boost/beast/http.hpp>

namespace http = boost::beast::http;

class HealthHandlerFixture : public ::testing::Test {
protected:
    HealthHandler handler;

    // HTTP request that all tests can reuse
    http::request<http::string_body> request;
    void SetUp() {
        request.method(http::verb::get);
        request.target("http://test.com/health");
        request.version(11); 
        request.set(http::field::host, "localhost");
        request.set(http::field::user_agent, "tester");
        request.body() = "foo bar";
        request.prepare_payload();
    }
};

// Checks if Health Handler returns proper 200 OK response 
TEST_F(HealthHandlerFixture, Returns200OK) {
    std::unique_ptr<http::response<http::string_body>> response = handler.handle_request(request);
    EXPECT_EQ(response->result(), http::status::ok);
    EXPECT_EQ(response->version(), request.version());
    ASSERT_TRUE(response->find(http::field::content_type) != response->end());
    EXPECT_EQ((*response)[http::field::content_type], "text/plain");
    EXPECT_EQ(response->body(), "OK");
}
