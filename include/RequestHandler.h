#ifndef REQUEST_HANDLER_H
#define REQUEST_HANDLER_H

#include <boost/beast/http.hpp>

namespace http = boost::beast::http;

// Common request handler interface that should be inherited by all request handlers
class RequestHandler {
protected:
    std::string path_;
    std::string root_dir_;
public:
    RequestHandler(const std::string &path, const std::string &root_dir);
    virtual ~RequestHandler() = default;

    virtual http::response<http::string_body> handle_request(const http::request<http::string_body>& request) = 0;
};


#endif  // REQUEST_HANDLER_H