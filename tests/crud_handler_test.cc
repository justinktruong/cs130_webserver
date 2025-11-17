#include <gtest/gtest.h>
#include <boost/beast/http.hpp>
#include <filesystem>
#include "CRUDHandler.h"

namespace http = boost::beast::http;
namespace fs = std::filesystem;

// Helper to build a POST request
static http::request<http::string_body> make_post(const std::string& target, const std::string& body) {
    http::request<http::string_body> req;
    req.method(http::verb::post);
    req.target(target);
    req.version(11);
    req.set(http::field::host, "localhost");
    req.set(http::field::content_type, "application/json");
    req.body() = body;
    req.prepare_payload();
    return req;
}

class CRUDHandlerCreateFixture : public ::testing::Test {
protected:
    std::string temp_root;
    std::unique_ptr<RequestHandler> handler; // built via factory method

    void SetUp() override {
        // Use a unique temp directory for each test run
        temp_root = (fs::temp_directory_path() / fs::path("crud_test_root_" + std::to_string(std::rand()))).string();
        fs::create_directories(temp_root);
        HandlerArguments args{{"data_path", temp_root}, {"location", "/api"}};
        handler = CRUDHandler::create_handler(args);
    }

    void TearDown() override {
        std::error_code ec;
        fs::remove_all(temp_root, ec); // cleanup
    }
};

// Test successful creation returns 201 and JSON id
TEST_F(CRUDHandlerCreateFixture, CreateReturns201AndIdJSON) {
    auto request = make_post("/api/Shoes", "{\"color\":\"red\"}");
    auto response = handler->handle_request(request);
    ASSERT_EQ(response->result(), http::status::created);
    ASSERT_EQ((*response)[http::field::content_type], "application/json");
    std::string body = response->body();
    // Expect format {"id": N}
    ASSERT_NE(body.find("{\"id\": "), std::string::npos);
}

// Test that file actually written and ID is numeric and starts at 1
TEST_F(CRUDHandlerCreateFixture, FileCreatedWithSequentialId) {
    auto request1 = make_post("/api/Books", "{\"title\":\"A\"}");
    auto response1 = handler->handle_request(request1);
    ASSERT_EQ(response1->result(), http::status::created);
    std::string body1 = response1->body();
    // Extract id number
    size_t pos = body1.find("{\"id\": ");
    ASSERT_NE(pos, std::string::npos);
    size_t start = pos + 7; // length of {"id": 
    size_t end = body1.find('}', start);
    ASSERT_NE(end, std::string::npos);
    std::string id_str = body1.substr(start, end - start);
    // Trim spaces
    id_str.erase(0, id_str.find_first_not_of(' '));
    id_str.erase(id_str.find_last_not_of(' ') + 1);
    ASSERT_EQ(id_str, "1");
    fs::path expected_file = fs::path(temp_root) / "Books" / id_str;
    ASSERT_TRUE(fs::exists(expected_file));
}

// Test invalid method returns 405
TEST_F(CRUDHandlerCreateFixture, NonPostReturns405) {
    http::request<http::string_body> bad_req;
    bad_req.method(http::verb::get);
    bad_req.target("/api/Shoes");
    bad_req.version(11);
    auto response = handler->handle_request(bad_req);
    ASSERT_EQ(response->result(), http::status::method_not_allowed);
}

// Test invalid entity name rejected
TEST_F(CRUDHandlerCreateFixture, InvalidEntityNameRejected) {
    auto request = make_post("/api/Bad/Name", "{}"); // contains slash beyond prefix+entity
    auto response = handler->handle_request(request);
    ASSERT_EQ(response->result(), http::status::bad_request);
}

// Test missing entity name (POST directly to prefix)
TEST_F(CRUDHandlerCreateFixture, MissingEntityNameRejected) {
    auto request = make_post("/api", "{}");
    auto response = handler->handle_request(request);
    ASSERT_EQ(response->result(), http::status::bad_request);
}
