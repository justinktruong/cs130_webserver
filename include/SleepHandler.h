#pragma once
#include "RequestHandler.h"
#include <boost/beast/http.hpp>
#include <memory>
#include <string>
#include <map>

namespace http = boost::beast::http;
using HandlerArguments = std::map<std::string, std::string>;

/**
 * SleepHandler - A blocking handler for testing multi-threaded request handling
 * 
 * This handler sleeps for a specified duration before responding, allowing
 * tests to verify that the server can handle simultaneous requests.
 * 
 * Configuration:
 *   - sleep_seconds: Number of seconds to sleep (default: 5)
 */
class SleepHandler : public RequestHandler {
public:
    explicit SleepHandler(const HandlerArguments& args);

    std::unique_ptr<http::response<http::string_body>> handle_request(
        const http::request<http::string_body>& request) override;
    std::string name() const override { return "SleepHandler"; }

    static std::unique_ptr<RequestHandler> create_handler(const HandlerArguments& args);

private:
    int sleep_seconds_;
};