#include "DefaultHandler.h"
#include <boost/log/trivial.hpp>
#include <boost/beast/http.hpp>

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