#ifndef DEFAULT_HANDLER_H
#define DEFAULT_HANDLER_H

#include "RequestHandler.h"
#include <boost/beast/http.hpp>
#include <map>
#include <string>

using HandlerArguments = std::map<std::string, std::string>;
namespace http = boost::beast::http;

class DefaultHandler : public RequestHandler
{
public:
    std::unique_ptr<http::response<http::string_body>> handle_request( const http::request<http::string_body> &request) override;
    std::string name() const override { return "DefaultHandler"; }
    static std::unique_ptr<RequestHandler> create_handler(const HandlerArguments& args);
};

#endif // DEFAULT_HANDLER_H