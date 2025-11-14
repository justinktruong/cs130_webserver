#ifndef CRUD_HANDLER_H
#define CRUD_HANDLER_H

#include "RequestHandler.h"
#include <boost/beast/http.hpp>
#include <map>
#include <string>
#include <memory>

namespace http = boost::beast::http;
using HandlerArguments = std::map<std::string, std::string>;

// CRUDHandler implements creation of JSON entities via POST /<location>/<Entity>
// For now we only implement Create (POST). Retrieve will be added later.
class CRUDHandler : public RequestHandler {
public:
    explicit CRUDHandler(const std::string& data_root, const std::string& api_prefix);
    std::unique_ptr<http::response<http::string_body>> handle_request(const http::request<http::string_body>& request) override;

    static std::unique_ptr<RequestHandler> create_handler(const HandlerArguments& args);

private:
    std::string data_root_;
    std::string api_prefix_; // Normalized location prefix from config (e.g. /api)

    bool is_valid_entity(const std::string& name) const;
    bool is_valid_id(const std::string& id) const;
    std::unique_ptr<http::response<http::string_body>> handle_create(const std::string& entity,
                                                                     const http::request<http::string_body>& request);
    std::unique_ptr<http::response<http::string_body>> handle_retrieve(const std::string& entity,
                                                                       const std::string& id,
                                                                       const http::request<http::string_body>& request);
};

#endif // CRUD_HANDLER_H
