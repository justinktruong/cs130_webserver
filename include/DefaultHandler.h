#ifndef DEFAULT_HANDLER_H
#define DEFAULT_HANDLER_H

#include "RequestHandler.h"
#include <boost/beast/http.hpp>

namespace http = boost::beast::http;

class DefaultHandler : public RequestHandler
{
public:
    http::response<http::string_body> handle_request(const http::request<http::string_body> &request) override;
};

#endif // DEFAULT_HANDLER_H