#include "RequestHandlerFactory.h"
#include "RequestHandler.h"
#include <map>
#include <string>
#include <boost/beast/http.hpp>
#include <boost/log/trivial.hpp>

namespace http = boost::beast::http;
using HandlerConfiguration = std::map<std::string, std::string>;

// At startup, register all request handlers with a string of their name and their create_handler method
// e.g. factory.register_factory("EchoHandler", &EchoHandler::create_handler)
void RequestHandlerFactory::register_factory(const std::string& handler_type, HandlerFactory factory) {
    registry_[handler_type] = factory;
}


// The Factory checks if there the handler is in the registry 
// If the handler exists, it returns a pointer to the handler's create_handler method
std::unique_ptr<RequestHandler> RequestHandlerFactory::get_handler(const std::string& handler_type, const HandlerConfiguration& args) const {
    auto it = registry_.find(handler_type);
    if (it == registry_.end()) {
        BOOST_LOG_TRIVIAL(info) << "No factory registered for handler type: " << handler_type << " Creating default handler.";
        return registry_.at("DefaultHandler")(args);
    }
    return it->second(args);
}