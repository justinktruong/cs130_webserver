#ifndef ECHO_HANDLER_H
#define ECHO_HANDLER_H

#include "RequestHandler.h"
#include <boost/beast/http.hpp>

namespace http = boost::beast::http;

// Common request handler interface that should be inherited by all request handlers
class EchoHandler: public RequestHandler {
public:
    http::response<http::string_body> handle_request(const http::request<http::string_body>& request) override;
};


#endif  // ECHO_REQUEST_HANDLER_H