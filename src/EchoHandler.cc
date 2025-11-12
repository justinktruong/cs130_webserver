#include "EchoHandler.h"
#include "RequestHandlerFactory.h"
#include <map>
#include <string>
#include <boost/log/trivial.hpp>
#include <boost/beast/http.hpp>

using HandlerArguments = std::map<std::string, std::string>;
namespace http = boost::beast::http;

// refactored by gpt
std::unique_ptr<http::response<http::string_body>>
EchoHandler::handle_request(const http::request<http::string_body> &request)
{
    auto response = std::make_unique<http::response<http::string_body>>();

    // Set status/version/type
    response->version(request.version());
    response->result(http::status::ok); 
    response->set(http::field::content_type, "text/plain");  

    // Reconstruct request to echo
    std::ostringstream request_text;

    request_text << request.method_string() << " "
                 << request.target() << " HTTP/"
                 << (request.version() / 10) << "."
                 << (request.version() % 10) << "\r\n";

    for (auto const& field : request) {
        request_text << field.name_string() << ": "
                     << field.value() << "\r\n";
    }

    request_text << "\r\n" << request.body();

    // Put echoed request text into response
    response->body() = request_text.str();
    response->prepare_payload(); // Sets Content-Length and related headers

    BOOST_LOG_TRIVIAL(info) << "ECHO_HANDLER: "
                            << request.method_string()
                            << " '" << request.target() << "'"
                            << " -> Status: " << response->result_int();

    return response;
}


std::unique_ptr<RequestHandler> EchoHandler::create_handler(const HandlerArguments& args) {
    BOOST_LOG_TRIVIAL(info) << "FACTORY: Created EchoHandler";
    return std::make_unique<EchoHandler>();
}