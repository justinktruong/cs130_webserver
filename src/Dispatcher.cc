#include "Dispatcher.h"
#include "RequestHandler.h"
#include "EchoHandler.h"
#include "StaticHandler.h"
#include "DefaultHandler.h"
#include <boost/beast/http.hpp>
#include <boost/log/trivial.hpp>
#include <map>
#include <string>

namespace http = boost::beast::http;

using HandlerConfiguration = std::map<std::string, std::string>;
using RoutingTable = std::map<std::string, HandlerConfiguration>;

Dispatcher::Dispatcher(RoutingTable routing_table) 
    : routing_table_(std::move(routing_table)) {}
   
// Takes the uri of the request and performs longest prefix match
std::string Dispatcher::FindLongestMatchingPrefix(const std::string& request_target) const {
    std::string uri = request_target;

    // Add a '/' in the beginning if missing and remove trailing '/'
    if (!uri.empty() && uri[0] != '/') {
        uri.insert(uri.begin(), '/');
    }
    while (uri.size() > 1 && uri.back() == '/') {
        uri.pop_back();
    }

    std::string best_match;
    if (routing_table_.count(uri)) best_match = uri;    // If uri is a single prefix (e.g. "/echo"), save as best match

    // Perform longest prefix match
    for (int i = 1; i < uri.size(); ++i) {
        if (uri[i] == '/') {
            std::string prefix = uri.substr(0, i);
            if (routing_table_.count(prefix)) {
                // update only if this prefix is longer than the current best
                if (prefix.size() > best_match.size()) {
                    best_match = prefix;
                }
            }
        }
    }

    // check the full URI at the end
    if (routing_table_.count(uri) && uri.size() > best_match.size()) {
        best_match = uri;
    }

    return best_match;
}

// GetRequestedParameter uses the matching prefix to check if there is a matching handler in the routing table
std::string Dispatcher::GetRequestedParameter(const std::string& prefix, std::string parameter) const {
    if (prefix.empty()) { 
        return ""; 
    }

    auto it = routing_table_.find(prefix);
    if (it == routing_table_.end()) {   
        return "";
    }

    const auto& handler_config = it->second;  
    auto param_type = handler_config.find(parameter);
    if (param_type == handler_config.end()) {
        return "";
    }
    return param_type->second;
}


std::unique_ptr<RequestHandler> Dispatcher::BuildHandler(const std::string& request_target) const {
    std::string prefix = FindLongestMatchingPrefix(request_target);
    std::string handler_type = GetRequestedParameter(prefix, "handler");

    // --- NEW LOGGING: Log the dispatch decision ---
    if (handler_type.empty())
    {
        BOOST_LOG_TRIVIAL(warning) << "Dispatch failed: No handler found for target: " << request_target;
    }
    else
    {
        BOOST_LOG_TRIVIAL(info) << "Dispatching request target '" << request_target << "' to Handler: " << handler_type;
    }

    std::string root_path = GetRequestedParameter(prefix, "root");
    if (handler_type == "EchoHandler") {
        return std::make_unique<EchoHandler>(prefix, root_path);
    } 
    else if (handler_type == "StaticHandler") {
        if (root_path.empty()) {
            BOOST_LOG_TRIVIAL(error) << "Configuration error: StaticHandler configured without 'root' path for prefix: " << prefix;
            return nullptr;
        }
        return std::make_unique<StaticHandler>(prefix, root_path);
    }
    else if (handler_type == "DefaultHandler") {
        return std::make_unique<DefaultHandler>(prefix, root_path);
    }
    else {
        return nullptr;
    }
}