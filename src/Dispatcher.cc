#include "Dispatcher.h"
#include "RequestHandler.h"
#include "EchoHandler.h"
#include <boost/beast/http.hpp>
#include <map>
#include <string>

namespace http = boost::beast::http;

using HandlerConfiguration = std::map<std::string, std::string>;
using RoutingTable = std::map<std::string, HandlerConfiguration>;

Dispatcher::Dispatcher(RoutingTable routing_table) 
    : routing_table_(std::move(routing_table)) {}
   
// FindMatchingPrefix takes the uri of the request and tries to find a match in the routing table
std::string Dispatcher::FindMatchingPrefix(const std::string& request_target) const {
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

    // Get the first prefix in the URI
    for (int i = 1; i < uri.size(); ++i) {
        if (uri[i] == '/') {
            std::string prefix = uri.substr(0, i); 
            if (routing_table_.count(prefix)) {
                best_match = prefix;
                break;
            }
        }
    }
    return best_match;
}

// GetHandlerType uses the matching prefix to check if there is a matching handler in the routing table
std::string Dispatcher::GetHandlerType(const std::string& request_target) const {
    const std::string request = FindMatchingPrefix(request_target);
    if (request.empty()) { 
        return ""; 
    }

    auto it = routing_table_.find(request);
    if (it == routing_table_.end()) {   
        return "";
    }

    const auto& handler_config = it->second;  
    auto handler = handler_config.find("handler");
    if (handler == handler_config.end()) {
        return "";
    }
    return handler->second;
}


std::unique_ptr<RequestHandler> Dispatcher::BuildHandler(const std::string& request_target) const {
    std::string handler_type = GetHandlerType(request_target);
    if (handler_type == "EchoHandler") {
        return std::make_unique<EchoHandler>();
    } 
    // For Lauren
    // Add a check for StaticHandler when implemented
    // To get the root path, you'll probably need add a function to look for "root" in the route table
    else {
        return nullptr;
    }
}