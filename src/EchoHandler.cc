#include "EchoHandler.h"
#include <boost/log/trivial.hpp>
#include <boost/beast/http.hpp>

namespace http = boost::beast::http;

http::response<http::string_body> EchoHandler::handle_request(const http::request<http::string_body> &request)
{
    http::response<http::string_body> response;

    // Set the response's status verion, code, and content type
    response.version(request.version());
    response.result(http::status::ok); 
    response.set(http::field::content_type, "text/plain");  

    // Reconstruct the request to echo (got help from ChatGPT)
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

    // Store request text into response's body
    response.body() = request_text.str();
    // Set response's content length
    response.prepare_payload();

        BOOST_LOG_TRIVIAL(info) << "ECHO_HANDLER: "
                            << request.method_string()
                            << " '" << request.target() << "'"
                            << " -> Status: " << response.result_int();

    return response;
}