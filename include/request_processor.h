#ifndef REQUEST_PROCESSOR_H
#define REQUEST_PROCESSOR_H

#include <string>

// Struct to store the result of processing incoming data
struct ReadResult {
    bool request_complete;
    std::string response;
    std::string updated_buffer;
};

ReadResult process_request_data(const std::string& current_buffer, const char* new_data, size_t bytes_transferred);

#endif // REQUEST_PROCESSOR_H