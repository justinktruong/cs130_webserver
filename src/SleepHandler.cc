#include "SleepHandler.h"
#include <boost/beast/http.hpp>
#include <boost/log/trivial.hpp>
#include <thread>
#include <chrono>
#include <map>
#include <string>

using HandlerArguments = std::map<std::string, std::string>;
namespace http = boost::beast::http;

SleepHandler::SleepHandler(const HandlerArguments& args) {
    auto it = args.find("sleep_seconds");
    if (it != args.end()) {
        sleep_seconds_ = std::stoi(it->second);
    }
}

std::unique_ptr<http::response<http::string_body>>
SleepHandler::handle_request(const http::request<http::string_body>& request)
{
    // Log the start of the sleep with thread ID
    BOOST_LOG_TRIVIAL(info) << "SLEEP_HANDLER: Starting to sleep for " 
                            << sleep_seconds_ << " seconds";

    // Sleep for the specified duration
    std::this_thread::sleep_for(std::chrono::seconds(sleep_seconds_));

    // Log wake up
    BOOST_LOG_TRIVIAL(info) << "SLEEP_HANDLER: Woke up after " 
                            << sleep_seconds_ << " seconds";

    // Create response
    auto response = std::make_unique<http::response<http::string_body>>();
    response->version(request.version());
    response->result(http::status::ok);
    response->set(http::field::content_type, "text/plain");
    
    // Include information about the sleep in the response
    response->body() = "Slept for " + std::to_string(sleep_seconds_) + " seconds\n";
    response->prepare_payload();

    BOOST_LOG_TRIVIAL(info) << "SLEEP_HANDLER: "
                            << request.method_string()
                            << " '" << request.target() << "'"
                            << " -> Status: " << response->result_int()
                            << " (after " << sleep_seconds_ << "s sleep)";

    return response;
}

std::unique_ptr<RequestHandler> SleepHandler::create_handler(const HandlerArguments& args) {
    auto sleep_it = args.find("sleep_seconds");
    if (sleep_it != args.end()) {
        try {
            int sleep_val = std::stoi(sleep_it->second);
            if (sleep_val <= 0) {
                BOOST_LOG_TRIVIAL(warning) << "Failed to build SleepHandler. sleep_seconds must be a positive integer, got: " << sleep_it->second;
                return nullptr;
            }
        } catch (const std::invalid_argument&) {
            BOOST_LOG_TRIVIAL(warning) << "Failed to build SleepHandler. sleep_seconds must be a valid integer, got: " << sleep_it->second;
            return nullptr;
        } catch (const std::out_of_range&) {
            BOOST_LOG_TRIVIAL(warning) << "Failed to build SleepHandler. sleep_seconds value out of range: " << sleep_it->second;
            return nullptr;
        }
    }
    else {
        BOOST_LOG_TRIVIAL(warning) << "Failed to build SleepHandler. Missing sleep_seconds argument.";
        return nullptr;
    }

    BOOST_LOG_TRIVIAL(info) << "FACTORY: Created SleepHandler";
    return std::make_unique<SleepHandler>(args);
}