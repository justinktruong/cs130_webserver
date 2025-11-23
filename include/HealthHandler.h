#ifndef HEALTH_HANDLER_H
#define HEALTH_HANDLER_H

#include "RequestHandler.h"
#include <map>
#include <string>
#include <boost/beast/http.hpp>

using HandlerArguments = std::map<std::string, std::string>;
namespace http = boost::beast::http;

class HealthHandler: public RequestHandler {
public:
    std::unique_ptr<http::response<http::string_body>> handle_request(const http::request<http::string_body> &request) override;
    std::string name() const override { return "HealthHandler"; }
    static std::unique_ptr<RequestHandler> create_handler(const HandlerArguments& args);
};

#endif  // HEALTH_HANDLER_H