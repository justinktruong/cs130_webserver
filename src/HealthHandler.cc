#include "HealthHandler.h"
#include "RequestHandlerFactory.h"
#include <map>
#include <string>
#include <boost/log/trivial.hpp>
#include <boost/beast/http.hpp>

using HandlerArguments = std::map<std::string, std::string>;
namespace http = boost::beast::http;

// Always returns 200 Ok
std::unique_ptr<http::response<http::string_body>>
HealthHandler::handle_request(const http::request<http::string_body> &request)
{
    auto response = std::make_unique<http::response<http::string_body>>();
    response->version(request.version());
    response->result(http::status::ok); 
    response->set(http::field::content_type, "text/plain");  
    response->body() = "OK";
    response->prepare_payload();

    BOOST_LOG_TRIVIAL(info) << "HEALTH_HANDLER: "
                            << request.method_string()
                            << " '" << request.target() << "'"
                            << " -> Status: " << response->result_int();

    return response;
}


std::unique_ptr<RequestHandler> HealthHandler::create_handler(const HandlerArguments& args) {
    BOOST_LOG_TRIVIAL(info) << "FACTORY: Created HealthHandler";
    return std::make_unique<HealthHandler>();
}