#include <gtest/gtest.h>
#include <boost/beast/http.hpp>
#include <filesystem>
#include <fstream>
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

// Helper to build a PUT request
static http::request<http::string_body> make_put(const std::string& target, const std::string& body) {
    http::request<http::string_body> req;
    req.method(http::verb::put);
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

// Test successful update of existing entity returns 200 OK
TEST_F(CRUDHandlerCreateFixture, UpdateExistingEntityReturns200) {
    // First create an entity
    auto create_req = make_post("/api/Books", "{\"title\":\"Original\"}");
    auto create_res = handler->handle_request(create_req);
    ASSERT_EQ(create_res->result(), http::status::created);
    
    // Extract the ID from the response
    std::string body = create_res->body();
    size_t pos = body.find("{\"id\": ");
    ASSERT_NE(pos, std::string::npos);
    size_t start = pos + 7;
    size_t end = body.find('}', start);
    ASSERT_NE(end, std::string::npos);
    std::string id_str = body.substr(start, end - start);
    id_str.erase(0, id_str.find_first_not_of(' '));
    id_str.erase(id_str.find_last_not_of(' ') + 1);
    
    // Now update it
    auto update_req = make_put("/api/Books/" + id_str, "{\"title\":\"Updated\"}");
    auto update_res = handler->handle_request(update_req);
    ASSERT_EQ(update_res->result(), http::status::ok);
    ASSERT_EQ((*update_res)[http::field::content_type], "application/json");
    
    // Verify the file was actually updated
    fs::path file_path = fs::path(temp_root) / "Books" / id_str;
    ASSERT_TRUE(fs::exists(file_path));
    std::ifstream ifs(file_path);
    std::string content((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
    ASSERT_EQ(content, "{\"title\":\"Updated\"}");
}

// Test update of non-existent entity creates it and returns 201 Created
TEST_F(CRUDHandlerCreateFixture, UpdateNonExistentEntityCreatesIt) {
    auto request = make_put("/api/Books/999", "{\"title\":\"NewEntity\"}");
    auto response = handler->handle_request(request);
    ASSERT_EQ(response->result(), http::status::created);
    ASSERT_EQ((*response)[http::field::content_type], "application/json");
    
    // Verify the file was created
    fs::path file_path = fs::path(temp_root) / "Books" / "999";
    ASSERT_TRUE(fs::exists(file_path));
    std::ifstream ifs(file_path);
    std::string content((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
    ASSERT_EQ(content, "{\"title\":\"NewEntity\"}");
}

// Test update with invalid entity name returns specific error
TEST_F(CRUDHandlerCreateFixture, UpdateInvalidEntityNameReturnsSpecificError) {
    auto request = make_put("/api/Invalid/Name/1", "{}");
    auto response = handler->handle_request(request);
    ASSERT_EQ(response->result(), http::status::bad_request);
    ASSERT_EQ(response->body(), "Invalid entity name");
}

// Test update with invalid id returns specific error
TEST_F(CRUDHandlerCreateFixture, UpdateInvalidIdReturnsSpecificError) {
    auto request = make_put("/api/Books/abc", "{}");
    auto response = handler->handle_request(request);
    ASSERT_EQ(response->result(), http::status::bad_request);
    ASSERT_EQ(response->body(), "Invalid id");
}

// Test update actually modifies file content
TEST_F(CRUDHandlerCreateFixture, UpdateModifiesFileContent) {
    // Create entity
    auto create_req = make_post("/api/Items", "{\"value\":\"old\"}");
    auto create_res = handler->handle_request(create_req);
    ASSERT_EQ(create_res->result(), http::status::created);
    
    // Extract ID
    std::string body = create_res->body();
    size_t pos = body.find("{\"id\": ");
    size_t start = pos + 7;
    size_t end = body.find('}', start);
    std::string id_str = body.substr(start, end - start);
    id_str.erase(0, id_str.find_first_not_of(' '));
    id_str.erase(id_str.find_last_not_of(' ') + 1);
    
    // Update with new content
    auto update_req = make_put("/api/Items/" + id_str, "{\"value\":\"new\"}");
    auto update_res = handler->handle_request(update_req);
    ASSERT_EQ(update_res->result(), http::status::ok);
    
    // Verify content changed
    fs::path file_path = fs::path(temp_root) / "Items" / id_str;
    std::ifstream ifs(file_path);
    std::string content((std::istreambuf_iterator<char>(ifs)), std::istreambuf_iterator<char>());
    ASSERT_EQ(content, "{\"value\":\"new\"}");
    ASSERT_NE(content, "{\"value\":\"old\"}");
}
