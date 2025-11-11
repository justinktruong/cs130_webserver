#include "DefaultHandler.h"
#include <boost/log/trivial.hpp>
#include <boost/beast/http.hpp>
#include <map>
#include <string>

using HandlerArguments = std::map<std::string, std::string>;
namespace http = boost::beast::http;

http::response<http::string_body> DefaultHandler::handle_request(const http::request<http::string_body> &request)
{
    http::response<http::string_body> response{http::status::not_found, request.version()};
    response.set(http::field::content_type, "text/plain");
    response.body() = "404 Not Found";
    response.prepare_payload(); // sets Content-Length and other headers

    BOOST_LOG_TRIVIAL(info) << "DEFAULT_HANDLER: "
                            << request.method_string()
                            << " '" << request.target() << "'"
                            << " -> Status: " << response.result_int();

    return response;
}


std::unique_ptr<RequestHandler> DefaultHandler::create_handler(const HandlerArguments& args) {
    BOOST_LOG_TRIVIAL(info) << "FACTORY: Created DefaultHandler";
    return std::make_unique<DefaultHandler>();
}