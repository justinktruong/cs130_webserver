#include <gtest/gtest.h>
#include "Dispatcher.h"
#include "config_parser.h"
#include <boost/beast/http.hpp>
#include <map>
#include <string>

namespace http = boost::beast::http;

using HandlerConfiguration = std::map<std::string, std::string>;
using RoutingTable = std::map<std::string, HandlerConfiguration>;

class TestableDispatcher : public Dispatcher {
public:
    TestableDispatcher(RoutingTable routing_table)
        : Dispatcher(std::move(routing_table)) {}

    using Dispatcher::FindLongestMatchingPrefix;
    using Dispatcher::GetRequestedParameter;
};

class DispatcherFixture : public ::testing::Test {
protected:
    // Parses config file
    NginxConfigParser parser;
    NginxConfig out_config;

    http::request<http::string_body> request;
    RoutingTable routing_table;

    void SetUp() {
        parser.Parse("example_configs/server_config", &out_config);
        routing_table = out_config.buildRoutingTable();

        request.method(http::verb::get);
        request.target("/echo/test");
        request.version(11); 
        request.set(http::field::host, "localhost");
        request.set(http::field::user_agent, "tester");
        request.body() = "foo bar";
        request.prepare_payload();
    }
};

// Test if Dispatcher can correctly get the best match
TEST_F(DispatcherFixture, FindBestPrefixForEcho) {
    TestableDispatcher dispatcher(routing_table);
    std::string match = dispatcher.FindLongestMatchingPrefix(std::string(request.target()));
    EXPECT_EQ(match, "/echo"); 
}

// Test if Dispatcher can correctly get the correct handler
TEST_F(DispatcherFixture, FindCorrectHandlerForEcho) {
    TestableDispatcher dispatcher(routing_table);
    std::string match = dispatcher.GetRequestedParameter("/echo", "handler");
    EXPECT_EQ(match, "EchoHandler"); 
}

// Test if Dispatcher can correctly make the correct handler
// Asked ChatGPT to help me write this test
TEST_F(DispatcherFixture, CreatesEchoHandler) {
    TestableDispatcher dispatcher(routing_table);
    auto handler = dispatcher.BuildHandler(request.target());
    ASSERT_NE(handler, nullptr);
    EXPECT_NE(dynamic_cast<EchoHandler*>(handler.get()), nullptr);
}

// Test if Dispatcher returns nullptr on requets that do not exists
TEST_F(DispatcherFixture, ReturnNullPtr) {
    TestableDispatcher dispatcher(routing_table);
    auto handler = dispatcher.BuildHandler("/test");
    EXPECT_EQ(handler, nullptr);
}

// Test if Dispatcher adds missing '/'
TEST_F(DispatcherFixture, AddsMissingSlash) {
    TestableDispatcher dispatcher(routing_table);
    std::string match = dispatcher.FindLongestMatchingPrefix("echo");
    EXPECT_EQ(match, "/echo"); 
}

// Test if Dispatcher removes trailing '/'
TEST_F(DispatcherFixture, RemoveTrailingSlash) {
    TestableDispatcher dispatcher(routing_table);
    std::string match = dispatcher.FindLongestMatchingPrefix("/echo//////");
    EXPECT_EQ(match, "/echo"); 
}

// Test if Dispatcher's GetRequestedParameter returns "" on invalid requets
TEST_F(DispatcherFixture, SinglePrefix) {
    TestableDispatcher dispatcher(routing_table);
    std::string match = dispatcher.GetRequestedParameter("/test", "handler");
    EXPECT_EQ(match, ""); 
}

// Test if Dispatcher creates a StaticHandler with the correct root path
TEST_F(DispatcherFixture, CreatesStaticHandler) {
    TestableDispatcher dispatcher(routing_table);

    // Example URL that should match a static handler in the routing table
    std::string static_url = "/static/index.html";

    auto handler = dispatcher.BuildHandler(static_url);
    ASSERT_NE(handler, nullptr);

    // Check that the handler is a StaticHandler
    auto static_handler = dynamic_cast<StaticHandler*>(handler.get());
    ASSERT_NE(static_handler, nullptr);
}

// Test if Dispatcher can handle nested route cases (longest prefix match)
TEST_F(DispatcherFixture, HandlesNestedRoutes) {
    // Create a routing table with nested static paths
    RoutingTable nested_routing_table = {
        {"/static", {{"handler", "StaticHandler"}, {"root", "./public"}}},
        {"/static/images", {{"handler", "StaticHandler"}, {"root", "./images"}}}
    };

    TestableDispatcher dispatcher(nested_routing_table);

    // Request targets a nested route
    std::string match = dispatcher.FindLongestMatchingPrefix("/static/images/pic.jpg");

    // The longest prefix match should be "/static/images"
    EXPECT_EQ(match, "/static/images");
}
