#include <gtest/gtest.h>
#include <boost/beast/http.hpp>
#include "CRUDHandler.h"
#include "FakeFileSystem.h"
#include <memory>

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

// Helper to build a DELETE request
static http::request<http::string_body> make_delete(const std::string& target) {
    http::request<http::string_body> req;
    req.method(http::verb::delete_);
    req.target(target);
    req.version(11);
    req.set(http::field::host, "localhost");
    req.prepare_payload();
    return req;
}

// Extract numeric id from {"id": N}
static std::string extract_id(const std::string& body) {
    size_t pos = body.find("{\"id\": ");
    if (pos == std::string::npos) {
        return "";
    }
    size_t start = pos + 7;
    size_t end = body.find('}', start);
    if (end == std::string::npos) {
        return "";
    }
    std::string id = body.substr(start, end - start);
    id.erase(0, id.find_first_not_of(' '));
    if (!id.empty()) {
        id.erase(id.find_last_not_of(' ') + 1);
    }
    return id;
}

// Helper to build a GET request
static http::request<http::string_body> make_get(const std::string& target) {
    http::request<http::string_body> req;
    req.method(http::verb::get);
    req.target(target);
    req.version(11);
    req.set(http::field::host, "localhost");
    req.prepare_payload();
    return req;
}

class CRUDHandlerTest : public ::testing::Test {
protected:
    std::string data_root_ = "/crud_data";
    std::shared_ptr<FakeFileSystem> fs_;
    std::unique_ptr<RequestHandler> handler; // built via factory method

    void SetUp() override {
        fs_ = std::make_shared<FakeFileSystem>();
        handler = std::make_unique<CRUDHandler>(data_root_, "/api", fs_);
    }

    void TearDown() override {
        // No-op, FakeFileSystem cleans up automatically
    }
};

// Test successful creation returns 201 and JSON id
TEST_F(CRUDHandlerTest, CreateReturns201AndIdJSON) {
    auto request = make_post("/api/Shoes", "{\"color\":\"red\"}");
    auto response = handler->handle_request(request);
    ASSERT_EQ(response->result(), http::status::created);
    ASSERT_EQ((*response)[http::field::content_type], "application/json");
    std::string body = response->body();
    // Expect format {"id": N}
    ASSERT_NE(body.find("{\"id\": "), std::string::npos);
}

// Test that file actually written and ID is numeric and starts at 1
TEST_F(CRUDHandlerTest, FileCreatedWithSequentialId) {
    auto request1 = make_post("/api/Books", "{\"title\":\"A\"}");
    auto response1 = handler->handle_request(request1);
    ASSERT_EQ(response1->result(), http::status::created);
    std::string id_str = extract_id(response1->body());
    ASSERT_EQ(id_str, "1");
    fs::path expected_file = fs::path(data_root_) / "Books" / id_str;
    std::error_code ec;
    ASSERT_TRUE(fs_->is_regular_file(expected_file, ec));
}

// Test invalid method returns 405
TEST_F(CRUDHandlerTest, NonPostReturns405) {
    http::request<http::string_body> bad_req;
    bad_req.method(http::verb::patch); // PATCH is not supported (only POST, GET, PUT, DELETE are)
    bad_req.target("/api/Shoes");
    bad_req.version(11);
    auto response = handler->handle_request(bad_req);
    ASSERT_EQ(response->result(), http::status::method_not_allowed);
}

// Test invalid entity name rejected
TEST_F(CRUDHandlerTest, InvalidEntityNameRejected) {
    auto request = make_post("/api/Bad/Name", "{}"); // contains slash beyond prefix+entity
    auto response = handler->handle_request(request);
    ASSERT_EQ(response->result(), http::status::bad_request);
}

// Test missing entity name (POST directly to prefix)
TEST_F(CRUDHandlerTest, MissingEntityNameRejected) {
    auto request = make_post("/api", "{}");
    auto response = handler->handle_request(request);
    ASSERT_EQ(response->result(), http::status::bad_request);
}

// Test successful update of existing entity returns 200 OK
TEST_F(CRUDHandlerTest, UpdateExistingEntityReturns200) {
    // First create an entity
    std::string id_str = "1";
    fs::path file_path = fs::path(data_root_) / "Books" / id_str;
    fs_->add_file(file_path, "{\"title\":\"Original\"}");
    
    // Now update it
    auto update_req = make_put("/api/Books/" + id_str, "{\"title\":\"Updated\"}");
    auto update_res = handler->handle_request(update_req);
    ASSERT_EQ(update_res->result(), http::status::ok);
    ASSERT_EQ((*update_res)[http::field::content_type], "application/json");

    // Verify the file was actually updated
    auto ifs = fs_->open_for_read(file_path);
    ASSERT_NE(ifs, nullptr);
    std::string content((std::istreambuf_iterator<char>(*ifs)), std::istreambuf_iterator<char>());
    ASSERT_EQ(content, "{\"title\":\"Updated\"}");
}

// Test update of non-existent entity returns 404
TEST_F(CRUDHandlerTest, UpdateNonExistentEntityReturns404) {
    auto request = make_put("/api/Books/999", "{\"title\":\"DoesNotExist\"}");
    auto response = handler->handle_request(request);
    ASSERT_EQ(response->result(), http::status::not_found);
    ASSERT_EQ(response->body(), "Not found");
}

// Test update with invalid entity name returns specific error
TEST_F(CRUDHandlerTest, UpdateInvalidEntityNameReturnsSpecificError) {
    auto request = make_put("/api/Invalid/Name/1", "{}");
    auto response = handler->handle_request(request);
    ASSERT_EQ(response->result(), http::status::bad_request);
    ASSERT_EQ(response->body(), "Invalid entity name");
}

// Test update with invalid id returns specific error
TEST_F(CRUDHandlerTest, UpdateInvalidIdReturnsSpecificError) {
    auto request = make_put("/api/Books/abc", "{}");
    auto response = handler->handle_request(request);
    ASSERT_EQ(response->result(), http::status::bad_request);
    ASSERT_EQ(response->body(), "Invalid id");
}

// Test update actually modifies file content
TEST_F(CRUDHandlerTest, UpdateModifiesFileContent) {
    // Create entity
    std::string id_str = "1";
    fs::path file_path = fs::path(data_root_) / "Items" / id_str;
    fs_->add_file(file_path, "{\"value\":\"old\"}");
    
    // Update with new content
    auto update_req = make_put("/api/Items/" + id_str, "{\"value\":\"new\"}");
    auto update_res = handler->handle_request(update_req);
    ASSERT_EQ(update_res->result(), http::status::ok);
    
    // Verify content changed
    auto ifs = fs_->open_for_read(file_path);
    std::string content((std::istreambuf_iterator<char>(*ifs)), std::istreambuf_iterator<char>());
    ASSERT_EQ(content, "{\"value\":\"new\"}");
    ASSERT_NE(content, "{\"value\":\"old\"}");
}

// Test deleting existing entity removes file and returns 200
TEST_F(CRUDHandlerTest, DeleteExistingEntityReturns200) {
    auto create_req = make_post("/api/Games", "{\"name\":\"Chess\"}");
    handler->handle_request(create_req);
    std::string id_str = "1";
    fs::path file_path = fs::path(data_root_) / "Games" / id_str;
    std::error_code ec;
    ASSERT_TRUE(fs_->exists(file_path));

    auto delete_req = make_delete("/api/Games/" + id_str);
    auto delete_res = handler->handle_request(delete_req);
    ASSERT_EQ(delete_res->result(), http::status::ok);
    ASSERT_EQ((*delete_res)[http::field::content_type], "application/json");
    ASSERT_FALSE(fs_->exists(file_path));
}

// Test deleting non-existent entity returns 404
TEST_F(CRUDHandlerTest, DeleteNonExistentEntityReturns404) {
    auto delete_req = make_delete("/api/Games/999");
    auto delete_res = handler->handle_request(delete_req);
    ASSERT_EQ(delete_res->result(), http::status::not_found);
    ASSERT_EQ(delete_res->body(), "Not found");
}

// Test delete with invalid entity name returns specific error
TEST_F(CRUDHandlerTest, DeleteInvalidEntityNameReturnsSpecificError) {
    auto delete_req = make_delete("/api/Invalid/Name/1");
    auto delete_res = handler->handle_request(delete_req);
    ASSERT_EQ(delete_res->result(), http::status::bad_request);
    ASSERT_EQ(delete_res->body(), "Invalid entity name");
}

// Test delete with invalid id returns specific error
TEST_F(CRUDHandlerTest, DeleteInvalidIdReturnsSpecificError) {
    auto delete_req = make_delete("/api/Games/abc");
    auto delete_res = handler->handle_request(delete_req);
    ASSERT_EQ(delete_res->result(), http::status::bad_request);
    ASSERT_EQ(delete_res->body(), "Invalid id");
}

// Test delete requires entity and id path segments
TEST_F(CRUDHandlerTest, DeleteMissingIdReturnsBadRequest) {
    auto delete_req = make_delete("/api/Games");
    auto delete_res = handler->handle_request(delete_req);
    ASSERT_EQ(delete_res->result(), http::status::bad_request);
}

// Test retrieve with invalid entity name returns specific error
TEST_F(CRUDHandlerTest, RetrieveInvalidEntityNameReturnsSpecificError) {
    auto request = make_get("/api/Invalid-Entity!/1");
    auto response = handler->handle_request(request);
    ASSERT_EQ(response->result(), http::status::bad_request);
    ASSERT_EQ(response->body(), "Invalid entity name");
}

// Test retrieve with invalid id returns specific error
TEST_F(CRUDHandlerTest, RetrieveInvalidIdReturnsSpecificError) {
    auto request = make_get("/api/Books/not-a-number");
    auto response = handler->handle_request(request);
    ASSERT_EQ(response->result(), http::status::bad_request);
    ASSERT_EQ(response->body(), "Invalid id");
}

// New Fixture for payload size tests
class CRUDHandlerPayloadLimitTest : public ::testing::Test {
protected:
    std::string data_root_ = "/crud_data";
    std::shared_ptr<FakeFileSystem> fs_;
    std::unique_ptr<RequestHandler> handler_with_limit;
    static constexpr size_t PAYLOAD_LIMIT = 10; // A small limit for testing

    void SetUp() override {
        fs_ = std::make_shared<FakeFileSystem>();
        // Instantiate handler directly with a small payload limit
        handler_with_limit = std::make_unique<CRUDHandler>(data_root_, "/api", fs_, PAYLOAD_LIMIT);
    }
};

// Test POST with payload over the limit
TEST_F(CRUDHandlerPayloadLimitTest, PostPayloadTooLarge) {
    std::string large_body(PAYLOAD_LIMIT + 1, 'a');
    auto request = make_post("/api/Items", large_body);
    auto response = handler_with_limit->handle_request(request);
    ASSERT_EQ(response->result(), http::status::payload_too_large);
    ASSERT_EQ(response->body(), "Payload too large");
}

// Test POST with payload at the limit
TEST_F(CRUDHandlerPayloadLimitTest, PostPayloadAtLimit) {
    std::string body_at_limit(PAYLOAD_LIMIT, 'a');
    auto request = make_post("/api/Items", body_at_limit);
    auto response = handler_with_limit->handle_request(request);
    ASSERT_EQ(response->result(), http::status::created);
}

// Test PUT with payload over the limit
TEST_F(CRUDHandlerPayloadLimitTest, PutPayloadTooLarge) {
    // Pre-create an entity to update
    fs_->add_file("/crud_data/Items/1", "{}");
    
    std::string large_body(PAYLOAD_LIMIT + 1, 'b');
    auto request = make_put("/api/Items/1", large_body);
    auto response = handler_with_limit->handle_request(request);
    ASSERT_EQ(response->result(), http::status::payload_too_large);
    ASSERT_EQ(response->body(), "Payload too large");
}
