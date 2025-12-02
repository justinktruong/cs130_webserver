#include "gtest/gtest.h"
#include "StaticHandler.h"
#include <boost/beast/http.hpp>
#include <fstream>
#include <string>
#include <sys/stat.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

namespace http = boost::beast::http;

// Test fixture for StaticHandler tests
// refactored using gpt
class StaticHandlerTest : public ::testing::Test {
protected:
    void SetUp() override {
        // Create a temporary test directory
        mkdir("test_static", 0755);
        
        // Create test files
        create_test_file("test_static/test.html", 
            "<html><body>Test HTML</body></html>");
        create_test_file("test_static/test.txt", 
            "This is a test text file.");
        create_test_file("test_static/test.jpg", 
            "fake jpg data");
        create_test_file("test_static/test.zip", 
            "fake zip data");
        create_test_file("test_static/test.pdf", 
            "fake pdf data");
    }

    void TearDown() override {
        // Clean up test files
        remove("test_static/test.html");
        remove("test_static/test.txt");
        remove("test_static/test.jpg");
        remove("test_static/test.zip");
        remove("test_static/test.pdf");
        rmdir("test_static");
    }

    void create_test_file(const std::string& path, const std::string& content) {
        std::ofstream file(path);
        file << content;
        file.close();
    }

    http::request<http::string_body> create_request(const std::string& target) {
        http::request<http::string_body> req;
        req.method(http::verb::get);
        req.target(target);
        req.version(11);
        return req;
    }
};

// Test: Successfully serve an HTML file
TEST_F(StaticHandlerTest, ServeHTMLFile) {
    StaticHandler handler("", "test_static");
    auto request = create_request("/test.html");
    auto response = handler.handle_request(request);

    EXPECT_EQ(response->result(), http::status::ok);
    EXPECT_EQ((*response)[http::field::content_type], "text/html");
    EXPECT_EQ(response->body(), "<html><body>Test HTML</body></html>");
}

// Test: Successfully serve a text file
TEST_F(StaticHandlerTest, ServeTextFile) {
    StaticHandler handler("", "test_static");
    auto request = create_request("/test.txt");
    auto response = handler.handle_request(request);

    EXPECT_EQ(response->result(), http::status::ok);
    EXPECT_EQ((*response)[http::field::content_type], "text/plain");
    EXPECT_EQ(response->body(), "This is a test text file.");
}

// Test: Serve JPEG with correct MIME type
TEST_F(StaticHandlerTest, ServeJPEGFile) {
    StaticHandler handler("", "test_static");
    auto request = create_request("/test.jpg");
    auto response = handler.handle_request(request);

    EXPECT_EQ(response->result(), http::status::ok);
    EXPECT_EQ((*response)[http::field::content_type], "image/jpeg");
    EXPECT_EQ(response->body(), "fake jpg data");
}

// Test: Serve ZIP with correct MIME type
TEST_F(StaticHandlerTest, ServeZIPFile) {
    StaticHandler handler("", "test_static");
    auto request = create_request("/test.zip");
    auto response = handler.handle_request(request);

    EXPECT_EQ(response->result(), http::status::ok);
    EXPECT_EQ((*response)[http::field::content_type], "application/zip");
    EXPECT_EQ(response->body(), "fake zip data");
}

// Test: Return 404 for non-existent file
TEST_F(StaticHandlerTest, FileNotFound) {
    StaticHandler handler("", "test_static");
    auto request = create_request("/nonexistent.html");
    auto response = handler.handle_request(request);

    EXPECT_EQ(response->result(), http::status::not_found);
    EXPECT_EQ((*response)[http::field::content_type], "text/plain");
    EXPECT_EQ(response->body(), "404 Not Found");
}

// Test: Prevent directory traversal attacks
TEST_F(StaticHandlerTest, PreventDirectoryTraversal) {
    StaticHandler handler("", "test_static");
    auto request = create_request("/../etc/passwd");
    auto response = handler.handle_request(request);

    EXPECT_EQ(response->result(), http::status::bad_request);
    EXPECT_EQ(response->body(), "400 Bad Request: Invalid path");
}

// Test: Handle paths with .. in the middle
TEST_F(StaticHandlerTest, PreventDirectoryTraversalMiddle) {
    StaticHandler handler("", "test_static");
    auto request = create_request("/test/../../../etc/passwd");
    auto response = handler.handle_request(request);

    EXPECT_EQ(response->result(), http::status::bad_request);
    EXPECT_EQ(response->body(), "400 Bad Request: Invalid path");
}

// Test: Handle query parameters in URL
TEST_F(StaticHandlerTest, StripQueryParameters) {
    StaticHandler handler("", "test_static");
    auto request = create_request("/test.txt?param=value");
    auto response = handler.handle_request(request);

    EXPECT_EQ(response->result(), http::status::ok);
    EXPECT_EQ((*response)[http::field::content_type], "text/plain");
    EXPECT_EQ(response->body(), "This is a test text file.");
}

// Test: Handle URL with leading slash
TEST_F(StaticHandlerTest, HandleLeadingSlash) {
    StaticHandler handler("", "test_static");
    auto request = create_request("/test.txt");
    auto response = handler.handle_request(request);

    EXPECT_EQ(response->result(), http::status::ok);
    EXPECT_EQ(response->body(), "This is a test text file.");
}

// Test: Handle base path with trailing slash
TEST_F(StaticHandlerTest, BasePathWithTrailingSlash) {
    StaticHandler handler("", "test_static/"); // Note trailing slash
    auto request = create_request("/test.txt");
    auto response = handler.handle_request(request);

    EXPECT_EQ(response->result(), http::status::ok);
    EXPECT_EQ(response->body(), "This is a test text file.");
}

// Test: Handle base path without trailing slash
TEST_F(StaticHandlerTest, BasePathWithoutTrailingSlash) {
    StaticHandler handler("", "test_static"); // No trailing slash
    auto request = create_request("/test.txt");
    auto response = handler.handle_request(request);

    EXPECT_EQ(response->result(), http::status::ok);
    EXPECT_EQ(response->body(), "This is a test text file.");
}

// Test: Case-insensitive extension matching
TEST_F(StaticHandlerTest, CaseInsensitiveExtension) {
    create_test_file("test_static/test.HTML", "<html>Upper case extension</html>");

    StaticHandler handler("", "test_static");
    auto request = create_request("/test.HTML");
    auto response = handler.handle_request(request);

    EXPECT_EQ(response->result(), http::status::ok);
    EXPECT_EQ((*response)[http::field::content_type], "text/html");
    
    remove("test_static/test.HTML");
}

// Test: Unknown file extension defaults to octet-stream
TEST_F(StaticHandlerTest, UnknownExtensionDefaultMIME) {
    create_test_file("test_static/test.unknown", "unknown file type");

    StaticHandler handler("", "test_static");
    auto request = create_request("/test.unknown");
    auto response = handler.handle_request(request);

    EXPECT_EQ(response->result(), http::status::ok);
    EXPECT_EQ((*response)[http::field::content_type], "application/octet-stream");
    
    remove("test_static/test.unknown");
}

// Test: Empty file
TEST_F(StaticHandlerTest, ServeEmptyFile) {
    create_test_file("test_static/empty.txt", "");

    StaticHandler handler("", "test_static");
    auto request = create_request("/empty.txt");
    auto response = handler.handle_request(request);

    EXPECT_EQ(response->result(), http::status::ok);
    EXPECT_EQ((*response)[http::field::content_type], "text/plain");
    EXPECT_EQ(response->body(), "");
    
    remove("test_static/empty.txt");
}

// Test: Response version matches request version
TEST_F(StaticHandlerTest, ResponseVersionMatchesRequest) {
    StaticHandler handler("", "test_static");
    auto request = create_request("/test.txt");
    request.version(11);  // HTTP/1.1
    auto response = handler.handle_request(request);

    EXPECT_EQ(response->version(), 11);
}

// Test: Common MIME types (.zip, .txt, .html, .jpg)
TEST_F(StaticHandlerTest, CommonMIMETypes) {
    create_test_file("test_static/test.zip", "fake zip");
    create_test_file("test_static/test.txt", "hello world");
    create_test_file("test_static/test.html", "<html></html>");
    create_test_file("test_static/test.jpg", "fake jpg data");

    StaticHandler handler("", "test_static");

    auto zip_response = handler.handle_request(create_request("/test.zip"));
    EXPECT_EQ((*zip_response)[http::field::content_type], "application/zip");

    auto txt_response = handler.handle_request(create_request("/test.txt"));
    EXPECT_EQ((*txt_response)[http::field::content_type], "text/plain");

    auto html_response = handler.handle_request(create_request("/test.html"));
    EXPECT_EQ((*html_response)[http::field::content_type], "text/html");

    auto jpg_response = handler.handle_request(create_request("/test.jpg"));
    EXPECT_EQ((*jpg_response)[http::field::content_type], "image/jpeg");

    remove("test_static/test.zip");
    remove("test_static/test.txt");
    remove("test_static/test.html");
    remove("test_static/test.jpg");
}

// Test: File with no extension 
TEST_F(StaticHandlerTest, FileWithNoExtension) {
    create_test_file("test_static/README", "This is a readme file with no extension");

    StaticHandler handler("", "test_static");
    auto request = create_request("/README");
    auto response = handler.handle_request(request);

    EXPECT_EQ(response->result(), http::status::ok);
    EXPECT_EQ((*response)[http::field::content_type], "application/octet-stream");
    EXPECT_EQ(response->body(), "This is a readme file with no extension");
    
    remove("test_static/README");
}

// Test: Handle empty path after stripping prefix and slashes
TEST_F(StaticHandlerTest, EmptyPathAfterStripping) {
    // Use a URL prefix to trigger the empty path case
    StaticHandler handler("/static", "test_static");

    // Request only the prefix with no file path
    auto request = create_request("/static");
    auto response = handler.handle_request(request);

    EXPECT_EQ(response->result(), http::status::bad_request);
    EXPECT_EQ((*response)[http::field::content_type], "text/plain");
    EXPECT_EQ(response->body(), "400 Bad Request: Invalid path");
}


// Test: Return 403 for file without read permissions
TEST_F(StaticHandlerTest, PermissionDenied) {
    create_test_file("test_static/forbidden.txt", "You shall not pass!");
    
    // Remove all read permissions
    chmod("test_static/forbidden.txt", 0000);
    
    StaticHandler handler("", "test_static");
    auto request = create_request("/forbidden.txt");
    auto response = handler.handle_request(request);

    EXPECT_EQ(response->result(), http::status::forbidden);
    EXPECT_EQ((*response)[http::field::content_type], "text/plain");
    EXPECT_EQ(response->body(), "403 Forbidden: Permission denied");
    
    // Restore permissions for cleanup
    chmod("test_static/forbidden.txt", 0644);
    remove("test_static/forbidden.txt");
}

// Test: Return 403 for file with write-only permissions (no read)
TEST_F(StaticHandlerTest, WriteOnlyFile) {
    create_test_file("test_static/writeonly.txt", "Write only content");
    
    // Set write-only permission (no read)
    chmod("test_static/writeonly.txt", 0200);
    
    StaticHandler handler("", "test_static");
    auto request = create_request("/writeonly.txt");
    auto response = handler.handle_request(request);

    EXPECT_EQ(response->result(), http::status::forbidden);
    EXPECT_EQ((*response)[http::field::content_type], "text/plain");
    EXPECT_EQ(response->body(), "403 Forbidden: Permission denied");
    
    // Restore permissions for cleanup
    chmod("test_static/writeonly.txt", 0644);
    remove("test_static/writeonly.txt");
}

// Test: Successfully serve file with read permissions
TEST_F(StaticHandlerTest, FileWithReadPermission) {
    create_test_file("test_static/readable.txt", "Readable content");
    
    // Explicitly set read permission
    chmod("test_static/readable.txt", 0444); // read-only for all
    
    StaticHandler handler("", "test_static");
    auto request = create_request("/readable.txt");
    auto response = handler.handle_request(request);

    EXPECT_EQ(response->result(), http::status::ok);
    EXPECT_EQ((*response)[http::field::content_type], "text/plain");
    EXPECT_EQ(response->body(), "Readable content");
    
    chmod("test_static/readable.txt", 0644);
    remove("test_static/readable.txt");
}

// Test: 500 Internal Server Error - Socket file
// Unix domain sockets also cannot be read as regular files
TEST_F(StaticHandlerTest, ReadSocketFile) {
    // Create a Unix domain socket
    const char* socket_path = "test_static/test_socket";
    int sockfd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (sockfd != -1) {
        struct sockaddr_un addr;
        addr.sun_family = AF_UNIX;
        strncpy(addr.sun_path, socket_path, sizeof(addr.sun_path) - 1);
        
        // Bind creates the socket file in the filesystem
        if (bind(sockfd, (struct sockaddr*)&addr, sizeof(addr)) == 0) {
            StaticHandler handler("", "test_static");
            auto request = create_request("/test_socket");
            auto response = handler.handle_request(request);

            // Socket file exists but cannot be read as regular file
            // Expected: 500 Internal Server Error
            EXPECT_EQ(response->result(), http::status::internal_server_error);
            EXPECT_EQ(response->body(), "500 Internal Server Error: Failed to read file");
            
            close(sockfd);
            unlink(socket_path);
        } else {
            close(sockfd);
            // If bind fails, skip this test
            GTEST_SKIP() << "Could not create socket file for testing";
        }
    } else {
        // If socket creation fails, skip this test
        GTEST_SKIP() << "Could not create socket for testing";
    }
}