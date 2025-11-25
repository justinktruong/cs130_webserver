#include "gtest/gtest.h"
#include "SleepHandler.h"
#include <boost/beast/http.hpp>
#include <chrono>
#include <map>
#include <string>

namespace http = boost::beast::http;
using HandlerArguments = std::map<std::string, std::string>;

// Test fixture for SleepHandler
class SleepHandlerTest : public ::testing::Test {
protected:
    http::request<http::string_body> createRequest(const std::string& target = "/sleep") {
        http::request<http::string_body> req{http::verb::get, target, 11};
        req.set(http::field::host, "localhost");
        return req;
    }
};

// Test 1: Handler creation with missing arguments
// Covers: create_handler lines 70-71
TEST_F(SleepHandlerTest, DefaultSleepDuration) {
    HandlerArguments args;  // No sleep_seconds specified
    
    auto handler = SleepHandler::create_handler(args);
    
    EXPECT_EQ(handler, nullptr);
}

// Test 2: Handler creation with custom sleep duration
// Covers: Constructor with args.find() success path (line 16-17)
TEST_F(SleepHandlerTest, CustomSleepDuration) {
    HandlerArguments args;
    args["sleep_seconds"] = "1";
    
    auto handler = SleepHandler::create_handler(args);
    
    ASSERT_NE(handler, nullptr);
    EXPECT_EQ(handler->name(), "SleepHandler");
}

// Test 3: Handler actually sleeps and returns correct response
// Covers: handle_request lines 22-51 (all lines)
TEST_F(SleepHandlerTest, HandleRequestSleepsAndResponds) {
    HandlerArguments args;
    args["sleep_seconds"] = "1";  // 1 second for faster test
    
    auto handler = SleepHandler::create_handler(args);
    auto req = createRequest();
    
    // Measure execution time to verify sleep
    auto start = std::chrono::steady_clock::now();
    auto response = handler->handle_request(req);
    auto end = std::chrono::steady_clock::now();
    
    auto duration_ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
    
    // Verify sleep duration (at least 900ms for 1s sleep)
    EXPECT_GE(duration_ms, 900);
    EXPECT_LE(duration_ms, 1500);  // Not too much longer
    
    // Verify response
    ASSERT_NE(response, nullptr);
    EXPECT_EQ(response->result(), http::status::ok);
    EXPECT_EQ(response->at(http::field::content_type), "text/plain");
    EXPECT_NE(response->body().find("Slept for 1 seconds"), std::string::npos);
}

// Test 4: Different HTTP methods work
// Covers: handle_request with different request objects
TEST_F(SleepHandlerTest, HandlesPostRequest) {
    HandlerArguments args;
    args["sleep_seconds"] = "1";
    
    auto handler = SleepHandler::create_handler(args);
    
    // Test POST
    http::request<http::string_body> post_req{http::verb::post, "/sleep", 11};
    auto response = handler->handle_request(post_req);
    
    EXPECT_EQ(response->result(), http::status::ok);
    EXPECT_NE(response->body().find("Slept for 1 seconds"), std::string::npos);
}

// Test 5: Multiple sequential requests (reusability)
// Covers: Ensures handler can be called multiple times
TEST_F(SleepHandlerTest, MultipleRequests) {
    HandlerArguments args;
    args["sleep_seconds"] = "1";
    
    auto handler = SleepHandler::create_handler(args);
    auto req = createRequest();
    
    // First request
    auto response1 = handler->handle_request(req);
    EXPECT_EQ(response1->result(), http::status::ok);
    
    // Second request - handler should still work
    auto response2 = handler->handle_request(req);
    EXPECT_EQ(response2->result(), http::status::ok);
}

// Test 6: Config file has negative seconds
// Covers: Ensures create_handler returns nullptr
TEST_F(SleepHandlerTest, NegativeSeconds) {
    HandlerArguments args;
    args["sleep_seconds"] = "-1";
    
    auto handler = SleepHandler::create_handler(args);
    EXPECT_EQ(handler, nullptr);
}

// Test 7: Config file has non-integer seconds
// Covers: Ensures create_handler returns nullptr
TEST_F(SleepHandlerTest, NonIntSeconds) {
    HandlerArguments args;
    args["sleep_seconds"] = "foo bar";
    
    auto handler = SleepHandler::create_handler(args);
    EXPECT_EQ(handler, nullptr);
}

// Test 8: Config file has out of range seconds
// Covers: Ensures create_handler returns nullptr
TEST_F(SleepHandlerTest, OutOfRangeSeconds) {
    HandlerArguments args;
    args["sleep_seconds"] = "999999999999999999";
    
    auto handler = SleepHandler::create_handler(args);
    EXPECT_EQ(handler, nullptr);
}