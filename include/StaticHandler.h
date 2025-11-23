#ifndef STATIC_HANDLER_H
#define STATIC_HANDLER_H

#include "RequestHandler.h"
#include <boost/beast/http.hpp>
#include <map>
#include <string>

using HandlerArguments = std::map<std::string, std::string>;
namespace http = boost::beast::http;

// Handler for serving static files from a configured base directory
class StaticHandler : public RequestHandler {
public:
    // Constructor takes the URL prefix to strip (e.g., "/static")
    // and the root directory from which to serve files
    StaticHandler(const std::string &path, const std::string &root_dir);

    // Handles the HTTP request and returns a response with the file content or 404
    std::unique_ptr<http::response<http::string_body>> handle_request( const http::request<http::string_body> &request) override;
    std::string name() const override { return "StaticHandler"; }
    static std::unique_ptr<RequestHandler> create_handler(const HandlerArguments& args);

private:
    std::string path_;
    std::string root_dir_;
    std::string get_mime_type(const std::string& path) const;
    bool read_file(const std::string& path, std::string& content) const;
};

#endif  // STATIC_HANDLER_H
