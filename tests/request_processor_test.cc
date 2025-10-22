#include <gtest/gtest.h>
#include "request_processor.h"

TEST(ProcessRequestDataTest, NoDelimiterInBuffer) {
    std::string initial_buffer = "GET / HTTP/1.1\r\nHost: example.com\r\n";
    const char* new_data = "Some more data";
    size_t bytes_transferred = strlen(new_data);

    ReadResult result = process_request_data(initial_buffer, new_data, bytes_transferred);

    EXPECT_FALSE(result.request_complete);
    EXPECT_EQ(result.response, "");
    EXPECT_EQ(result.updated_buffer, initial_buffer + std::string(new_data, bytes_transferred));
}

TEST(ProcessRequestDataTest, DelimiterFoundInBuffer) {
    std::string initial_buffer = "GET / HTTP/1.1\r\nHost: example.com\r\n";
    const char* new_data = "\r\n\r\n";
    size_t bytes_transferred = 4;

    ReadResult result = process_request_data(initial_buffer, new_data, bytes_transferred);

    EXPECT_TRUE(result.request_complete);
    // Check that response contains expected status line and headers
    EXPECT_NE(result.response.find("HTTP/1.1 200 OK"), std::string::npos);
    EXPECT_NE(result.response.find("Content-Type: text/plain"), std::string::npos);

    // Content-Length should match size of updated buffer
    size_t expected_length = (initial_buffer + std::string(new_data, bytes_transferred)).size();
    EXPECT_NE(result.response.find("Content-Length: " + std::to_string(expected_length)), std::string::npos);

    // Response body should contain the updated buffer
    EXPECT_NE(result.response.find(result.updated_buffer), std::string::npos);

    // Buffer should be updated correctly
    EXPECT_EQ(result.updated_buffer, initial_buffer + std::string(new_data, bytes_transferred));
}

TEST(ProcessRequestDataTest, EmptyInitialBufferWithDelimiter) {
    std::string initial_buffer = "";
    const char* new_data = "GET / HTTP/1.1\r\n\r\n";
    size_t bytes_transferred = strlen(new_data);

    ReadResult result = process_request_data(initial_buffer, new_data, bytes_transferred);

    EXPECT_TRUE(result.request_complete);

    size_t expected_length = std::string(new_data, bytes_transferred).size();
    EXPECT_NE(result.response.find("Content-Length: " + std::to_string(expected_length)), std::string::npos);

    EXPECT_EQ(result.updated_buffer, std::string(new_data, bytes_transferred));
    EXPECT_NE(result.response.find(result.updated_buffer), std::string::npos);
}

//additional tests

// Delimiter split across current buffer and new data
TEST(ProcessRequestDataTest, DelimiterSplitAcrossBuffers) {
    std::string initial_buffer = "GET / HTTP/1.1\r\nHost: example.com\r";
    const char* new_data = "\n\r\n";
    size_t bytes_transferred = strlen(new_data);

    ReadResult result = process_request_data(initial_buffer, new_data, bytes_transferred);

    EXPECT_TRUE(result.request_complete);

    std::string expected_buffer = initial_buffer + std::string(new_data, bytes_transferred);
    EXPECT_EQ(result.updated_buffer, expected_buffer);
    EXPECT_NE(result.response.find("Content-Length: " + std::to_string(expected_buffer.size())), std::string::npos);
    EXPECT_NE(result.response.find(expected_buffer), std::string::npos);
}

// Multiple delimiters (simulate multiple requests concatenated)
TEST(ProcessRequestDataTest, MultipleRequestsInBuffer) {
    std::string initial_buffer = "GET /1 HTTP/1.1\r\n\r\nGET /2 HTTP/1.1\r\n\r\n";
    const char* new_data = "";
    size_t bytes_transferred = 0;

    ReadResult result = process_request_data(initial_buffer, new_data, bytes_transferred);

    EXPECT_TRUE(result.request_complete);
    EXPECT_EQ(result.updated_buffer, initial_buffer);
    EXPECT_NE(result.response.find("GET /1 HTTP/1.1"), std::string::npos);
    EXPECT_NE(result.response.find("GET /2 HTTP/1.1"), std::string::npos);
}

// Very large buffer
TEST(ProcessRequestDataTest, LargeBuffer) {
    std::string initial_buffer(10000, 'A'); // 10k 'A's
    const char* new_data = "\r\n\r\n";
    size_t bytes_transferred = 4;

    ReadResult result = process_request_data(initial_buffer, new_data, bytes_transferred);

    EXPECT_TRUE(result.request_complete);
    std::string expected_buffer = initial_buffer + std::string(new_data, bytes_transferred);
    EXPECT_EQ(result.updated_buffer, expected_buffer);
    EXPECT_NE(result.response.find("Content-Length: " + std::to_string(expected_buffer.size())), std::string::npos);
    EXPECT_NE(result.response.find(expected_buffer), std::string::npos);
}

// Single character delimiter spread over multiple calls
TEST(ProcessRequestDataTest, DelimiterOneCharAtATime) {
    std::string buffer;
    const char* chunks[] = {"\r", "\n", "\r", "\n"};
    ReadResult result;
    for (const auto& chunk : chunks) {
        result = process_request_data(buffer, chunk, 1);
        buffer = result.updated_buffer;
    }
    EXPECT_TRUE(result.request_complete);
    EXPECT_NE(result.response.find("\r\n\r\n"), std::string::npos);
}