#ifndef REQUEST_HANDLER_FACTORY_H
#define REQUEST_HANDLER_FACTORY_H

#include "RequestHandler.h"
#include <map>
#include <string>
#include <boost/beast/http.hpp>
#include <boost/log/trivial.hpp>

namespace http = boost::beast::http;
using HandlerConfiguration = std::map<std::string, std::string>;

// Used ChatGPT to help generate skeleton code 
class RequestHandlerFactory {
public:
    using HandlerFactory = std::unique_ptr<RequestHandler> (*)(const HandlerConfiguration&);

    void register_factory(const std::string& handler_type, HandlerFactory factory);
    std::unique_ptr<RequestHandler> get_handler(const std::string& handler_type, const HandlerConfiguration& args) const;

private:
    // Map of handler name and pointer to handler's create function 
    std::map<std::string, HandlerFactory> registry_;
};


#endif  // REQUEST_HANDLER_FACTORY_H