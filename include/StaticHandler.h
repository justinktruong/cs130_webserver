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
    // and the URL prefix to strip (e.g., "/static")
    explicit StaticHandler(const std::string& base_path, const std::string& url_prefix = "");

    // Handles the HTTP request and returns a response with the file content or 404
    http::response<http::string_body> handle_request(const http::request<http::string_body>& request) override;

private:
    std::string base_path_;
    std::string url_prefix_;  // URL prefix to remove from request.target()

    std::string get_mime_type(const std::string& path) const;
    bool read_file(const std::string& path, std::string& content) const;
    std::string sanitize_path(const std::string& url_path) const;
};

#endif  // STATIC_HANDLER_H
