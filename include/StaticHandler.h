#ifndef STATIC_HANDLER_H
#define STATIC_HANDLER_H

#include "RequestHandler.h"
#include <boost/beast/http.hpp>
#include <string>

namespace http = boost::beast::http;

// Handler for serving static files from a configured base directory
class StaticHandler : public RequestHandler {
public:
    // Constructor takes the base directory path where files are stored
    explicit StaticHandler(const std::string& base_path);
    
    // Handles the HTTP request and returns a response with the file content or 404
    http::response<http::string_body> handle_request(const http::request<http::string_body>& request) override;

private:
    std::string base_path_;
    
    // Helper function to determine MIME type based on file extension
    std::string get_mime_type(const std::string& path) const;
    
    // Helper function to read file contents
    bool read_file(const std::string& path, std::string& content) const;
    
    // Helper function to sanitize and validate the requested path
    std::string sanitize_path(const std::string& url_path) const;
};

#endif  // STATIC_HANDLER_H