#ifndef CRUD_HANDLER_H
#define CRUD_HANDLER_H

#include "RequestHandler.h"
#include <boost/beast/http.hpp>
#include <map>
#include <string>
#include <memory>

namespace http = boost::beast::http;
using HandlerArguments = std::map<std::string, std::string>;

// CRUDHandler implements CRUD operations for JSON entities:
// POST   /<location>/<Entity>        - Create entity (auto-generated ID)
// GET    /<location>/<Entity>/<ID>   - Retrieve entity by ID
// PUT    /<location>/<Entity>/<ID>   - Update or create entity with specific ID
// DELETE /<location>/<Entity>/<ID>   - Delete entity by ID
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
    std::unique_ptr<http::response<http::string_body>> handle_update(const std::string& entity,
                                                                     const std::string& id,
                                                                     const http::request<http::string_body>& request);
    std::unique_ptr<http::response<http::string_body>> handle_delete(const std::string& entity,
                                                                     const std::string& id,
                                                                     const http::request<http::string_body>& request);
};

#endif // CRUD_HANDLER_H
