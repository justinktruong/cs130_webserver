#include "request_processor.h"

ReadResult process_request_data(const std::string& current_buffer, const char* new_data, size_t bytes_transferred) {
    std::string updated_buffer = current_buffer + std::string(new_data, bytes_transferred);

    size_t delimiter_pos = updated_buffer.find("\r\n\r\n");
    if (delimiter_pos != std::string::npos) {
        std::string response =
            "HTTP/1.1 200 OK\r\n"
            "Content-Type: text/plain\r\n"
            "Content-Length: " + std::to_string(updated_buffer.size()) + "\r\n"
            "\r\n" +
            updated_buffer;
        return {true, response, updated_buffer};
    }

    return {false, "", updated_buffer};
}
