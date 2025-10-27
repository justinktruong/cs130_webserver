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

    using Dispatcher::FindMatchingPrefix;
    using Dispatcher::GetHandlerType;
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
    std::string match = dispatcher.FindMatchingPrefix(std::string(request.target()));
    EXPECT_EQ(match, "/echo"); 
}

// Test if Dispatcher can correctly get the correct handler
TEST_F(DispatcherFixture, FindCorrectHandlerForEcho) {
    TestableDispatcher dispatcher(routing_table);
    std::string match = dispatcher.GetHandlerType(std::string(request.target()));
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
    std::string match = dispatcher.FindMatchingPrefix(std::string("echo"));
    EXPECT_EQ(match, "/echo"); 
}

// Test if Dispatcher removes trailing '/'
TEST_F(DispatcherFixture, RemoveTrailingSlash) {
    TestableDispatcher dispatcher(routing_table);
    std::string match = dispatcher.FindMatchingPrefix(std::string("/echo//////"));
    EXPECT_EQ(match, "/echo"); 
}

// Test if Dispatcher's GetHandlerType returns "" on invalid requets
TEST_F(DispatcherFixture, SinglePrefix) {
    TestableDispatcher dispatcher(routing_table);
    std::string match = dispatcher.GetHandlerType(std::string("/test"));
    EXPECT_EQ(match, ""); 
}