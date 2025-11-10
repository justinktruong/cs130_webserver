#ifndef ECHO_HANDLER_H
#define ECHO_HANDLER_H

#include "RequestHandler.h"
#include <boost/beast/http.hpp>

namespace http = boost::beast::http;

class EchoHandler: public RequestHandler {
public:
    EchoHandler(const std::string &path, const std::string &root_dir) : RequestHandler(path, root_dir) {}
    http::response<http::string_body> handle_request(const http::request<http::string_body> &request) override;
};


#endif  // ECHO_REQUEST_HANDLER_H