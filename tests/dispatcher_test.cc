#include <gtest/gtest.h>
#include "Dispatcher.h"
#include "RequestHandlerFactory.h"
#include "EchoHandler.h"
#include "StaticHandler.h"
#include "DefaultHandler.h"
#include "config_parser.h"
#include <boost/beast/http.hpp>
#include <map>
#include <string>

namespace http = boost::beast::http;

using HandlerArguments = std::map<std::string, std::string>;
using RoutingTable = std::map<std::string, HandlerArguments>;

// refactored by gpt
class TestableDispatcher : public Dispatcher {
public:
    TestableDispatcher(RoutingTable routing_table, RequestHandlerFactory& factory)
        : Dispatcher(std::move(routing_table), factory) {}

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
    RequestHandlerFactory factory;

    void SetUp() {
        parser.Parse("example_configs/server_config", &out_config);
        routing_table = out_config.buildRoutingTable();

        factory = RequestHandlerFactory();
        factory.register_factory("EchoHandler", &EchoHandler::create_handler);
        factory.register_factory("StaticHandler", &StaticHandler::create_handler);
        factory.register_factory("DefaultHandler", &DefaultHandler::create_handler);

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
    TestableDispatcher dispatcher(routing_table, factory);
    std::string match = dispatcher.FindLongestMatchingPrefix(std::string(request.target()));
    EXPECT_EQ(match, "/echo"); 
}

// Test if Dispatcher can correctly get the correct handler
TEST_F(DispatcherFixture, FindCorrectHandlerForEcho) {
    TestableDispatcher dispatcher(routing_table, factory);
    std::string match = dispatcher.GetRequestedParameter("/echo", "handler");
    EXPECT_EQ(match, "EchoHandler"); 
}

// Test if Dispatcher can correctly make the correct handler
// Asked ChatGPT to help me write this test
TEST_F(DispatcherFixture, CreatesEchoHandler) {
    TestableDispatcher dispatcher(routing_table, factory);
    auto handler = dispatcher.BuildHandler(request.target());
    ASSERT_NE(handler, nullptr);
    EXPECT_NE(dynamic_cast<EchoHandler*>(handler.get()), nullptr);
}

// Test if Dispatcher returns DefaultHandler on URI that do not exists
TEST_F(DispatcherFixture, ReturnDefaultHandler) {
    TestableDispatcher dispatcher(routing_table, factory);
    auto handler = dispatcher.BuildHandler("/test");
    ASSERT_NE(handler, nullptr);

    auto* def = dynamic_cast<DefaultHandler*>(handler.get());
    ASSERT_NE(def, nullptr);

    http::request<http::string_body> req{http::verb::get, "/anything", 11};
    auto res = handler->handle_request(req);
    EXPECT_EQ(res->result(), http::status::not_found);
    EXPECT_FALSE(res->body().empty());
}

// Test if Dispatcher adds missing '/'
TEST_F(DispatcherFixture, AddsMissingSlash) {
    TestableDispatcher dispatcher(routing_table, factory);
    std::string match = dispatcher.FindLongestMatchingPrefix("echo");
    EXPECT_EQ(match, "/echo"); 
}

// Test if Dispatcher removes trailing '/'
TEST_F(DispatcherFixture, RemoveTrailingSlash) {
    TestableDispatcher dispatcher(routing_table, factory);
    std::string match = dispatcher.FindLongestMatchingPrefix("/echo//////");
    EXPECT_EQ(match, "/echo"); 
}

// Test if Dispatcher's GetRequestedParameter returns "" on invalid requets
TEST_F(DispatcherFixture, SinglePrefix) {
    TestableDispatcher dispatcher(routing_table, factory);
    std::string match = dispatcher.GetRequestedParameter("/test", "handler");
    EXPECT_EQ(match, ""); 
}

// Test if Dispatcher creates a StaticHandler with the correct root path
TEST_F(DispatcherFixture, CreatesStaticHandler) {
    TestableDispatcher dispatcher(routing_table, factory);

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

    TestableDispatcher dispatcher(nested_routing_table, factory);

    // Request targets a nested route
    std::string match = dispatcher.FindLongestMatchingPrefix("/static/images/pic.jpg");

    // The longest prefix match should be "/static/images"
    EXPECT_EQ(match, "/static/images");
}

// Test GetRequestedParameter with empty prefix (line check in GetRequestedParameter)
TEST_F(DispatcherFixture, GetRequestedParameterEmptyPrefix) {
    TestableDispatcher dispatcher(routing_table, factory);
    std::string result = dispatcher.GetRequestedParameter("", "handler");
    EXPECT_EQ(result, "");
}

// Test GetRequestedParameter with parameter that doesn't exist
TEST_F(DispatcherFixture, GetRequestedParameterNonExistentParameter) {
    TestableDispatcher dispatcher(routing_table, factory);
    std::string result = dispatcher.GetRequestedParameter("/echo", "nonexistent");
    EXPECT_EQ(result, "");
}

// Test BuildHandler with StaticHandler missing root path (error logging branch)
TEST_F(DispatcherFixture, StaticHandlerMissingRoot) {
    RoutingTable bad_routing_table = {
        {"/static", {{"handler", "StaticHandler"}}}  // Missing "root" parameter
    };
    
    TestableDispatcher dispatcher(bad_routing_table, factory);
    auto handler = dispatcher.BuildHandler("/static/test.html");
    EXPECT_EQ(handler, nullptr);
}

// Test FindLongestMatchingPrefix with single "/" (edge case for trailing slash removal)
TEST_F(DispatcherFixture, RootPathOnly) {
    RoutingTable root_routing_table = {
        {"/", {{"handler", "EchoHandler"}}}
    };
    
    TestableDispatcher dispatcher(root_routing_table, factory);
    std::string match = dispatcher.FindLongestMatchingPrefix("/");
    EXPECT_EQ(match, "/");
}

// Test FindLongestMatchingPrefix when full URI matches (final check in function)
TEST_F(DispatcherFixture, ExactFullURIMatch) {
    RoutingTable exact_routing_table = {
        {"/api", {{"handler", "EchoHandler"}}},
        {"/api/v1/users", {{"handler", "StaticHandler"}, {"root", "./users"}}}
    };
    
    TestableDispatcher dispatcher(exact_routing_table, factory);
    std::string match = dispatcher.FindLongestMatchingPrefix("/api/v1/users");
    EXPECT_EQ(match, "/api/v1/users");
}

// Test BuildHandler with unknown handler type (else branch returning DefaultHandler)
TEST_F(DispatcherFixture, UnknownHandlerType) {
    RoutingTable unknown_routing_table = {
        {"/unknown", {{"handler", "UnknownHandler"}}}
    };
    
    TestableDispatcher dispatcher(unknown_routing_table, factory);
    auto handler = dispatcher.BuildHandler("/unknown/path");
    ASSERT_NE(handler, nullptr);

    auto* def = dynamic_cast<DefaultHandler*>(handler.get());
    ASSERT_NE(def, nullptr);

    http::request<http::string_body> req{http::verb::get, "/anything", 11};
    auto res = handler->handle_request(req);
    EXPECT_EQ(res->result(), http::status::not_found);
    EXPECT_FALSE(res->body().empty());
}

// Test when full URI is longer than any prefix and should be the final match
TEST_F(DispatcherFixture, FullURILongerThanPrefix) {
    RoutingTable routing_table_with_longer_full_uri = {
        {"/api", {{"handler", "EchoHandler"}}},
        {"/api/v1/users/profile", {{"handler", "StaticHandler"}, {"root", "./profile"}}}
    };
    
    TestableDispatcher dispatcher(routing_table_with_longer_full_uri, factory);
    
    // This should match "/api" in the loop, but then line 49 updates to full URI
    std::string match = dispatcher.FindLongestMatchingPrefix("/api/v1/users/profile");
    EXPECT_EQ(match, "/api/v1/users/profile");
}
