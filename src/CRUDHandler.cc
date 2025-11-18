#include "CRUDHandler.h"
#include "FileSystem.h"
#include <boost/log/trivial.hpp>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <mutex>
#include <algorithm>
#include <cctype>
#include <vector>

namespace fs = std::filesystem;
namespace http = boost::beast::http;

// Global mutex to protect ID generation (simple approach for file-based store)
static std::mutex g_crud_id_mutex;

CRUDHandler::CRUDHandler(const std::string& data_root, const std::string& api_prefix, std::shared_ptr<IFileSystem> fs, size_t max_payload_size)
    : data_root_(data_root), api_prefix_(api_prefix), fs_(std::move(fs)), max_payload_size_(max_payload_size) {}

std::unique_ptr<RequestHandler> CRUDHandler::create_handler(const HandlerArguments& args) {
    // Expect arguments: handler CRUDHandler, data_path <root>, location <prefix>
    std::string data_path = "./crud_data";
    auto it = args.find("data_path");
    if (it != args.end()) {
        data_path = it->second;
    }
    std::string prefix = "/api";
    auto pit = args.find("location");
    if (pit != args.end()) {
        prefix = pit->second; // already normalized by config parser
    }
    BOOST_LOG_TRIVIAL(info) << "FACTORY: Created CRUDHandler root='" << data_path << "' prefix='" << prefix << "'";
    return std::make_unique<CRUDHandler>(data_path, prefix, std::make_shared<RealFileSystem>());
}

bool CRUDHandler::is_valid_entity(const std::string& name) const {
    if (name.empty()) return false;
    for (char c : name) {
        if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-')) {
            return false;
        }
    }
    return true;
}

bool CRUDHandler::is_valid_id(const std::string& id) const {
    if (id.empty()) return false;
    return std::all_of(id.begin(), id.end(), [](unsigned char c){ return std::isdigit(c); });
}

std::unique_ptr<http::response<http::string_body>>
CRUDHandler::handle_create(const std::string& entity, const http::request<http::string_body>& request) {
    auto res = std::make_unique<http::response<http::string_body>>();
    res->version(request.version());

    if (!is_valid_entity(entity)) {
        res->result(http::status::bad_request);
        res->set(http::field::content_type, "text/plain");
        res->body() = "Invalid entity name";
        res->prepare_payload();
        return res;
    }

    fs::path entity_dir = fs::path(data_root_) / entity;

    std::error_code ec;
    fs_->create_directories(entity_dir, ec);
    if (ec) {
        res->result(http::status::internal_server_error);
        res->set(http::field::content_type, "text/plain");
        res->body() = "Failed to create entity directory";
        res->prepare_payload();
        return res;
    }

    uint64_t new_id = 0;
    {
        std::lock_guard<std::mutex> lock(g_crud_id_mutex);
        // Find max numeric filename and increment
        uint64_t max_id = 0;
        for (const auto& path : fs_->list_directory(entity_dir, ec)) {
            if (ec) break; // ignore errors silently
            if (!fs_->is_regular_file(path, ec)) continue;
            std::string fname = path.filename().string();
            bool all_digits = !fname.empty() && std::all_of(fname.begin(), fname.end(), [](unsigned char c){ return std::isdigit(c); });
            if (all_digits) {
                try {
                    uint64_t val = std::stoull(fname);
                    if (val > max_id) max_id = val;
                } catch (...) {}
            }
        }
        new_id = max_id + 1;
        fs::path file_path = entity_dir / std::to_string(new_id);
        try {
            auto ofs = fs_->open_for_write(file_path);
            if (!ofs) {
                res->result(http::status::internal_server_error);
                res->set(http::field::content_type, "text/plain");
                res->body() = "Failed to open file for writing";
            }
            *ofs << request.body();
        } catch (const std::ios_base::failure& e) {
            BOOST_LOG_TRIVIAL(error) << "CRUDHandler: Filesystem error on create: " << e.what();
            res->result(http::status::internal_server_error);
            res->set(http::field::content_type, "text/plain");
            res->body() = "A filesystem error occurred.";
        }
    }

    res->result(http::status::created);
    res->set(http::field::content_type, "application/json");
    res->body() = std::string("{\"id\": ") + std::to_string(new_id) + "}";
    res->prepare_payload();
    BOOST_LOG_TRIVIAL(info) << "CRUDHandler: Created entity='" << entity << "' id=" << new_id;
    return res;
}

std::unique_ptr<http::response<http::string_body>>
CRUDHandler::handle_list(const std::string& entity,
                         const http::request<http::string_body>& request) {
    auto res = std::make_unique<http::response<http::string_body>>();
    res->version(request.version());

    if (!is_valid_entity(entity)) {
        res->result(http::status::bad_request);
        res->set(http::field::content_type, "text/plain");
        res->body() = "Invalid entity name";
        res->prepare_payload();
        return res;
    }

    fs::path entity_dir = fs::path(data_root_) / entity;

    if (!fs_->exists(entity_dir)) {
        // Return empty array if directory doesn't exist
        res->result(http::status::ok);
        res->set(http::field::content_type, "application/json");
        res->body() = "[]";
        res->prepare_payload();
        return res;
    }

    std::vector<std::string> ids;
    std::error_code ec;
    for (const auto& path : fs_->list_directory(entity_dir, ec)) {
        if (ec) break;
        if (!fs_->is_regular_file(path, ec)) continue;
        std::string fname = path.filename().string();
        // Only include files with numeric names (valid IDs)
        if (!fname.empty() &&
            std::all_of(fname.begin(), fname.end(),
                        [](unsigned char c){ return std::isdigit(c); })) {
            ids.push_back(fname);
        }
    }

    // Sort IDs numerically
    std::sort(ids.begin(), ids.end(), [](const std::string& a, const std::string& b) {
        try {
            return std::stoull(a) < std::stoull(b);
        } catch (...) {
            return a < b;
        }
    });

    // Build JSON array of IDs (as numbers for consistency with create response)
    std::ostringstream json_array;
    json_array << "[";
    for (size_t i = 0; i < ids.size(); ++i) {
        if (i > 0) json_array << ", ";
        json_array << ids[i]; // numeric strings -> JSON numbers
    }
    json_array << "]";

    res->result(http::status::ok);
    res->set(http::field::content_type, "application/json");
    res->body() = json_array.str();
    res->prepare_payload();
    BOOST_LOG_TRIVIAL(info) << "CRUDHandler: Listed entity='" << entity
                            << "' found " << ids.size() << " IDs";
    return res;
}

std::unique_ptr<http::response<http::string_body>>
CRUDHandler::handle_retrieve(const std::string& entity, const std::string& id, const http::request<http::string_body>& request) {
    auto res = std::make_unique<http::response<http::string_body>>();
    res->version(request.version());

    if (!is_valid_entity(entity)) {
        res->result(http::status::bad_request);
        res->set(http::field::content_type, "text/plain");
        res->body() = "Invalid entity name";
        res->prepare_payload();
        return res;
    }
    if (!is_valid_id(id)) {
        res->result(http::status::bad_request);
        res->set(http::field::content_type, "text/plain");
        res->body() = "Invalid id";
        res->prepare_payload();
        return res;
    }

    fs::path file_path = fs::path(data_root_) / entity / id;
    auto ifs = fs_->open_for_read(file_path);
    if (!ifs) {
        res->result(http::status::not_found);
        res->set(http::field::content_type, "text/plain");
        res->body() = "Not found";
        res->prepare_payload();
        return res;
    }
    std::string content((std::istreambuf_iterator<char>(*ifs)), std::istreambuf_iterator<char>());
    res->result(http::status::ok);
    res->set(http::field::content_type, "application/json");
    res->body() = content;
    res->prepare_payload();
    BOOST_LOG_TRIVIAL(info) << "CRUDHandler: Retrieved entity='" << entity << "' id=" << id;
    return res;
}

std::unique_ptr<http::response<http::string_body>>
CRUDHandler::handle_update(const std::string& entity, const std::string& id, const http::request<http::string_body>& request) {
    auto res = std::make_unique<http::response<http::string_body>>();
    res->version(request.version());

    if (!is_valid_entity(entity)) {
        res->result(http::status::bad_request);
        res->set(http::field::content_type, "text/plain");
        res->body() = "Invalid entity name";
        res->prepare_payload();
        return res;
    }

    if (!is_valid_id(id)) {
        res->result(http::status::bad_request);
        res->set(http::field::content_type, "text/plain");
        res->body() = "Invalid id";
        res->prepare_payload();
        return res;
    }

    fs::path file_path = fs::path(data_root_) / entity / id;
    
    // Only update if file exists, return 404 if it doesn't
    if (!fs_->exists(file_path)) {
        res->result(http::status::not_found);
        res->set(http::field::content_type, "text/plain");
        res->body() = "Not found";
        res->prepare_payload();
        return res;
    }
    
    try {
        auto ofs = fs_->open_for_write(file_path);
        if (!ofs) {
            res->result(http::status::internal_server_error);
            res->set(http::field::content_type, "text/plain");
            res->body() = "Failed to open file for writing";
        }
        *ofs << request.body();
    } catch (const std::ios_base::failure& e) {
        BOOST_LOG_TRIVIAL(error) << "CRUDHandler: Filesystem error on update: " << e.what();
        res->result(http::status::internal_server_error);
        res->set(http::field::content_type, "text/plain");
        res->body() = "A filesystem error occurred.";
    }

    
    res->result(http::status::ok);
    res->set(http::field::content_type, "application/json");
    res->body() = std::string("{\"id\": ") + id + "}";
    res->prepare_payload();
    BOOST_LOG_TRIVIAL(info) << "CRUDHandler: Updated entity='" << entity << "' id=" << id;
    return res;
}

std::unique_ptr<http::response<http::string_body>>
CRUDHandler::handle_delete(const std::string& entity, const std::string& id, const http::request<http::string_body>& request) {
    auto res = std::make_unique<http::response<http::string_body>>();
    res->version(request.version());

    if (!is_valid_entity(entity)) {
        res->result(http::status::bad_request);
        res->set(http::field::content_type, "text/plain");
        res->body() = "Invalid entity name";
        res->prepare_payload();
        return res;
    }

    if (!is_valid_id(id)) {
        res->result(http::status::bad_request);
        res->set(http::field::content_type, "text/plain");
        res->body() = "Invalid id";
        res->prepare_payload();
        return res;
    }

    fs::path file_path = fs::path(data_root_) / entity / id;

    std::error_code ec;
    bool removed = fs_->remove(file_path, ec);

    if (ec == std::errc::no_such_file_or_directory) {
        res->result(http::status::not_found);
        res->set(http::field::content_type, "text/plain");
        res->body() = "Not found";
        res->prepare_payload();
        return res;
    }
    
    if (!removed || ec) { // Some other error occurred
        res->result(http::status::internal_server_error);
        res->set(http::field::content_type, "text/plain");
        res->body() = "Failed to delete file";
        res->prepare_payload();
        return res;
    }

    res->result(http::status::ok);
    res->set(http::field::content_type, "application/json");
    res->body() = std::string("{\"id\": ") + id + "}";
    res->prepare_payload();
    BOOST_LOG_TRIVIAL(info) << "CRUDHandler: Deleted entity='" << entity << "' id=" << id;
    return res;
}

std::unique_ptr<http::response<http::string_body>>
CRUDHandler::handle_request(const http::request<http::string_body>& request) {
    // Handle POST create, GET list/retrieve, PUT update, DELETE delete.
    std::string target = std::string(request.target());
    auto qpos = target.find('?');
    if (qpos != std::string::npos) target = target.substr(0, qpos);
    if (target.size() > 1 && target.back() == '/') target.pop_back();
    if (target.rfind(api_prefix_, 0) != 0) {
        auto res = std::make_unique<http::response<http::string_body>>(http::status::not_found, request.version());
        res->set(http::field::content_type, "text/plain");
        res->body() = "Not handled by CRUDHandler";
        res->prepare_payload();
        return res;
    }
    std::string remainder = target.substr(api_prefix_.size());
    if (!remainder.empty() && remainder[0] == '/') remainder.erase(0, 1);

    // Split remainder on '/'
    std::vector<std::string> parts;
    std::stringstream ss(remainder);
    std::string segment;
    while (std::getline(ss, segment, '/')) {
        if (!segment.empty()) parts.push_back(segment);
    }

    if (request.method() == http::verb::post) {
        if (request.body().size() > max_payload_size_) {
            auto res = std::make_unique<http::response<http::string_body>>(http::status::payload_too_large, request.version());
            res->set(http::field::content_type, "text/plain");
            res->body() = "Payload too large";
            res->prepare_payload();
            return res;
        }
        if (parts.size() != 1) {
            auto res = std::make_unique<http::response<http::string_body>>(http::status::bad_request, request.version());
            res->set(http::field::content_type, "text/plain");
            res->body() = "POST should be /prefix/<Entity>";
            res->prepare_payload();
            return res;
        }
        return handle_create(parts[0], request);
    }
    else if (request.method() == http::verb::get) {
        if (parts.size() == 1) {
            // GET /prefix/<Entity> -> list IDs
            return handle_list(parts[0], request);
        } else if (parts.size() == 2) {
            // GET /prefix/<Entity>/<ID> -> retrieve by ID
            return handle_retrieve(parts[0], parts[1], request);
        } else {
            auto res = std::make_unique<http::response<http::string_body>>(
                http::status::bad_request, request.version());
            res->set(http::field::content_type, "text/plain");
            res->body() = "GET should be /prefix/<Entity> or /prefix/<Entity>/<ID>";
            res->prepare_payload();
            return res;
        }
    }
    else if (request.method() == http::verb::put) {
        if (request.body().size() > max_payload_size_) {
            auto res = std::make_unique<http::response<http::string_body>>(http::status::payload_too_large, request.version());
            res->set(http::field::content_type, "text/plain");
            res->body() = "Payload too large";
            res->prepare_payload();
            return res;
        }
        // Check entity validity first (before path structure validation)
        // For consistency, return "Invalid entity name" whenever we detect an invalid entity name
        // If parts.size() > 2, the entity name must contain '/' which is invalid
        // If parts.size() >= 1, check if the entity name itself is valid
        if (parts.size() > 2 || (parts.size() >= 1 && !is_valid_entity(parts[0]))) {
            auto res = std::make_unique<http::response<http::string_body>>(http::status::bad_request, request.version());
            res->set(http::field::content_type, "text/plain");
            res->body() = "Invalid entity name";
            res->prepare_payload();
            return res;
        }
        if (parts.size() != 2) {
            auto res = std::make_unique<http::response<http::string_body>>(http::status::bad_request, request.version());
            res->set(http::field::content_type, "text/plain");
            res->body() = "PUT should be /prefix/<Entity>/<ID>";
            res->prepare_payload();
            return res;
        }
        return handle_update(parts[0], parts[1], request);
    }
    else if (request.method() == http::verb::delete_) {
        // Check entity validity first (before path structure validation)
        // For consistency, return "Invalid entity name" whenever we detect an invalid entity name
        // If parts.size() > 2, the entity name must contain '/' which is invalid
        // If parts.size() >= 1, check if the entity name itself is valid
        if (parts.size() > 2 || (parts.size() >= 1 && !is_valid_entity(parts[0]))) {
            auto res = std::make_unique<http::response<http::string_body>>(http::status::bad_request, request.version());
            res->set(http::field::content_type, "text/plain");
            res->body() = "Invalid entity name";
            res->prepare_payload();
            return res;
        }
        if (parts.size() != 2) {
            auto res = std::make_unique<http::response<http::string_body>>(http::status::bad_request, request.version());
            res->set(http::field::content_type, "text/plain");
            res->body() = "DELETE should be /prefix/<Entity>/<ID>";
            res->prepare_payload();
            return res;
        }
        return handle_delete(parts[0], parts[1], request);
    }

    auto res = std::make_unique<http::response<http::string_body>>(http::status::method_not_allowed, request.version());
    res->set(http::field::content_type, "text/plain");
    res->set(http::field::allow, "POST, GET, PUT, DELETE");
    res->body() = "Method not supported";
    res->prepare_payload();
    return res;
}
