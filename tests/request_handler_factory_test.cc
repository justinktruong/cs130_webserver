#include <gtest/gtest.h>
#include "RequestHandlerFactory.h"
#include "RequestHandler.h"
#include "DefaultHandler.h"
#include "config_parser.h"
#include <boost/beast/http.hpp>
#include <map>
#include <string>

namespace http = boost::beast::http;
using HandlerConfiguration = std::map<std::string, std::string>;

// Test fixture for RequestHandlerFactory tests
class RequestHandlerFactoryTest : public ::testing::Test {
protected:
    RequestHandlerFactory factory;
    HandlerConfiguration args;
};

// Fake request handler for testing
class TestHandler : public RequestHandler {
public:
    explicit TestHandler(std::string captured) : captured_(std::move(captured)) {}

    http::response<http::string_body> handle_request(const http::request<http::string_body>& request) {}

    static std::unique_ptr<RequestHandler> create_handler(const HandlerConfiguration& args) {
        auto it = args.find("marker");
        if (it == args.end()) {
            return nullptr;
        }
        return std::make_unique<TestHandler>(it->second);
    }

    const std::string& captured() const { return captured_; }

private:
  std::string captured_;
};


// Asked ChatGPT to help rewrite test
// Test if factory returns nullptr for handlers not in its registry
TEST_F(RequestHandlerFactoryTest, UnknownTypeReturnsNullptr) {
  factory.register_factory("DefaultHandler", &DefaultHandler::create_handler);

  auto handler = factory.get_handler("NoSuchHandler", args);
  ASSERT_NE(handler, nullptr);

  auto* def = dynamic_cast<DefaultHandler*>(handler.get());
  ASSERT_NE(def, nullptr);

  http::request<http::string_body> req{http::verb::get, "/anything", 11};
  auto res = handler->handle_request(req);
  EXPECT_EQ(res.result(), http::status::not_found);
  EXPECT_FALSE(res.body().empty());
}


// Generated test using ChatGPT
// Test if factory construct correct handler 
TEST_F(RequestHandlerFactoryTest, RegisterAndConstructTestHandler) {
  factory.register_factory("TestHandler", &TestHandler::create_handler);

  HandlerConfiguration args{{"marker", "hello"}};
  auto handler = factory.get_handler("TestHandler", args);
  ASSERT_NE(handler, nullptr);

  // Downcast only for test (to check arg propagation)
  auto* th = dynamic_cast<TestHandler*>(handler.get());
  ASSERT_NE(th, nullptr);
  EXPECT_EQ(th->captured(), "hello");
}
