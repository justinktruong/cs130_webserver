#ifndef DISPATCHER_H
#define DISPATCHER_H

#include "RequestHandler.h"
#include "EchoHandler.h"
#include <boost/beast/http.hpp>
#include <map>

namespace http = boost::beast::http;

using HandlerConfiguration = std::map<std::string, std::string>;
using RoutingTable = std::map<std::string, HandlerConfiguration>;

// Used ChatGPT to generate a skeleton class
class Dispatcher {
public:
    Dispatcher(RoutingTable routing_table);
    std::unique_ptr<RequestHandler> BuildHandler(const std::string& request_target) const;

protected:
    std::string FindMatchingPrefix(const std::string& request_target) const;
    std::string GetHandlerType(const std::string& request_target) const;
    
private:
    RoutingTable routing_table_;
};


#endif  // DISPATCHER_H