#include "DefaultHandler.h"
#include <boost/log/trivial.hpp>
#include <boost/beast/http.hpp>
#include <map>
#include <string>

using HandlerArguments = std::map<std::string, std::string>;
namespace http = boost::beast::http;

// refactored by gpt
std::unique_ptr<http::response<http::string_body>>
DefaultHandler::handle_request(const http::request<http::string_body> &request)
{
    auto response = std::make_unique<http::response<http::string_body>>(
        http::status::not_found,
        request.version()
    );

    response->set(http::field::content_type, "text/plain");
    response->body() = "404 Not Found";
    response->prepare_payload(); // Sets Content-Length and related headers

    BOOST_LOG_TRIVIAL(info) << "DEFAULT_HANDLER: "
                            << request.method_string()
                            << " '" << request.target() << "'"
                            << " -> Status: " << response->result_int();

    return response;
}

std::unique_ptr<RequestHandler> DefaultHandler::create_handler(const HandlerArguments& args) {
    BOOST_LOG_TRIVIAL(info) << "FACTORY: Created DefaultHandler";
    return std::make_unique<DefaultHandler>();
}