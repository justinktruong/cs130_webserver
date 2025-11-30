#include "MarkdownHandler.h"
#include <boost/beast/http.hpp>
#include <boost/log/trivial.hpp>
#include <fstream>
#include <sstream>
#include <filesystem>
#include <algorithm>

namespace http = boost::beast::http;
namespace fs = std::filesystem;
using HandlerArguments = std::map<std::string, std::string>;

MarkdownHandler::MarkdownHandler(const std::string& location, const std::string& root_dir, const std::string& default_file)
    : location_(location), root_dir_(root_dir), default_file_(default_file)
{
    // Ensure root_dir ends with a slash for consistent path joining
    if (!root_dir_.empty() && root_dir_.back() != '/')
    {
        root_dir_ += '/';
    }
}

std::unique_ptr<http::response<http::string_body>>
MarkdownHandler::handle_request(const http::request<http::string_body>& request)
{
    auto response = std::make_unique<http::response<http::string_body>>();
    response->version(request.version());
    response->keep_alive(request.keep_alive());
    
    // Extract the requested path
    std::string url_path = std::string(request.target());
    
    // Remove location prefix if present
    if (!location_.empty() && url_path.find(location_) == 0) {
        url_path = url_path.substr(location_.size());
    }
    
    // Strip query params
    size_t qpos = url_path.find('?');
    if (qpos != std::string::npos) {
        url_path = url_path.substr(0, qpos);
    }
    
    // Remove leading slashes
    while (!url_path.empty() && url_path[0] == '/') {
        url_path = url_path.substr(1);
    }
    
    // If empty or ends with /, use default file
    if (url_path.empty() || url_path.back() == '/') {
        url_path += default_file_;
    }
    
    // Check if URL has an extension (contains a dot in the filename)
    size_t last_slash = url_path.find_last_of('/');
    size_t last_dot = url_path.find_last_of('.');
    bool has_extension = (last_dot != std::string::npos && 
                         (last_slash == std::string::npos || last_dot > last_slash));
    
    // If it has an extension but it's not .md, return 415 Unsupported Media Type
    if (has_extension && url_path.substr(url_path.size() - 3) != ".md") {
        response->result(http::status::unsupported_media_type);
        response->set(http::field::content_type, "text/plain");
        response->body() = "415 Unsupported Media Type: Only .md files are supported";
        response->prepare_payload();
        BOOST_LOG_TRIVIAL(warning) << "MARKDOWN_HANDLER: Unsupported file type -> '" << url_path << "'";
        return response;
    }
    
    // Add .md extension if not present
    if (!has_extension) {
        url_path += ".md";
    }
    
    // Directory traversal protection
    if (url_path.find("..") != std::string::npos) {
        response->result(http::status::bad_request);
        response->set(http::field::content_type, "text/plain");
        response->body() = "400 Bad Request: Invalid path";
        response->prepare_payload();
        BOOST_LOG_TRIVIAL(warning) << "MARKDOWN_HANDLER: Directory traversal attempt blocked -> '" << url_path << "'";
        return response;
    }
    
    // Construct full filesystem path
    std::string file_path = root_dir_ + url_path;
    
    // Check if file exists and is accessible
    std::error_code ec;
    
    // Check if file exists
    if (!fs::exists(file_path, ec)) {
        if (ec) {
            // Error checking file existence (I/O error)
            response->result(http::status::internal_server_error);
            response->set(http::field::content_type, "text/plain");
            response->body() = "500 Internal Server Error: Failed to access file";
            response->prepare_payload();
            BOOST_LOG_TRIVIAL(error) << "MARKDOWN_HANDLER: I/O error accessing -> '" << file_path << "': " << ec.message();
            return response;
        }
        // File doesn't exist
        response->result(http::status::not_found);
        response->set(http::field::content_type, "text/plain");
        response->body() = "404 Not Found";
        response->prepare_payload();
        BOOST_LOG_TRIVIAL(warning) << "MARKDOWN_HANDLER: File not found -> '" << file_path << "'";
        return response;
    }
    
    // Check if we have read permissions
    auto perms = fs::status(file_path, ec).permissions();
    if (ec) {
        // Error getting file status
        response->result(http::status::internal_server_error);
        response->set(http::field::content_type, "text/plain");
        response->body() = "500 Internal Server Error: Failed to access file";
        response->prepare_payload();
        BOOST_LOG_TRIVIAL(error) << "MARKDOWN_HANDLER: I/O error getting file status -> '" << file_path << "': " << ec.message();
        return response;
    }
    
    // Check if file is readable (owner_read, group_read, or others_read)
    if ((perms & (fs::perms::owner_read | fs::perms::group_read | fs::perms::others_read)) == fs::perms::none) {
        response->result(http::status::forbidden);
        response->set(http::field::content_type, "text/plain");
        response->body() = "403 Forbidden: Permission denied";
        response->prepare_payload();
        BOOST_LOG_TRIVIAL(error) << "MARKDOWN_HANDLER: Permission denied -> '" << file_path << "'";
        return response;
    }
    
    // Read file content
    std::string markdown_content;
    if (!read_file(file_path, markdown_content)) {
        // Read failed (I/O error during read)
        response->result(http::status::internal_server_error);
        response->set(http::field::content_type, "text/plain");
        response->body() = "500 Internal Server Error: Failed to read file";
        response->prepare_payload();
        BOOST_LOG_TRIVIAL(error) << "MARKDOWN_HANDLER: I/O error reading -> '" << file_path << "'";
        return response;
    }
    
    // Convert markdown to HTML, also extracts title
    auto [html_body, title] = markdown_to_html(markdown_content);
    
    // Wrap in template
    std::string html = wrap_in_template(html_body, title);
    
    // Success
    response->result(http::status::ok);
    response->set(http::field::content_type, "text/html");
    response->body() = html;
    response->prepare_payload();
    
    BOOST_LOG_TRIVIAL(info) << "MARKDOWN_HANDLER: Served '" << file_path << "' (URL: " << url_path << ")";
    
    return response;
}

/*
Basic markdown to html func generated by GPT. Does the following

- Detects headings (# → <h1> … <h6>)
- Uses the first H1 as the page title
- Wraps all other non-empty lines in <p>
- Trims leading/trailing whitespace
- Skips blank lines
*/
std::pair<std::string, std::string> MarkdownHandler::markdown_to_html(const std::string& markdown) const
{
    std::ostringstream html;

    std::string title = "Documentation"; // Default title
    std::istringstream stream(markdown);
    std::string line;

    html << "<div class=\"markdown-content\">\n";

    while (std::getline(stream, line)) {
        // Trim leading/trailing spaces
        line.erase(0, line.find_first_not_of(" \t\r\n"));
        line.erase(line.find_last_not_of(" \t\r\n") + 1);

        if (line.empty()) {
            continue; // Skip blank lines for now
        }

        // Check for heading
        if (line.size() >= 2 && line[0] == '#') {
            size_t level = 0;
            while (level < line.size() && line[level] == '#' && level < 6) {
                ++level;
            }

            // Ensure there is a space after the hashes
            if (level < line.size() && line[level] == ' ') {
                std::string heading_text = line.substr(level + 0); // everything after `# `
                heading_text.erase(0, heading_text.find_first_not_of(" \t"));

                // Use first H1 as title
                if (level == 1 && title == "Documentation") {
                    title = heading_text;
                }

                html << "<h" << level << ">" << heading_text << "</h" << level << ">\n";
                continue;
            }
        }

        // Default: wrap line in paragraph
        html << "<p>" << line << "</p>\n";
    }

    html << "</div>\n";

    return {html.str(), title};
}

std::string MarkdownHandler::wrap_in_template(const std::string& html_body, 
                                               const std::string& title) const
{
    std::ostringstream html;
    
    html << R"(<!DOCTYPE html>
    <html lang="en">
    <head>
        <meta charset="UTF-8">
        <meta name="viewport" content="width=device-width, initial-scale=1.0">
        <title>)" << title << R"(</title>
        <style>
            body {
                max-width: 800px;
                margin: 0 auto;
                padding: 20px;
                font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, sans-serif;
                line-height: 1.6;
                color: #333;
            }
            .markdown-content {
                background-color: #f6f8fa;
                padding: 20px;
                border-radius: 6px;
            }
            pre {
                margin: 0;
                font-family: 'Courier New', monospace;
            }
            h1 {
                color: #24292e;
                border-bottom: 1px solid #eaecef;
                padding-bottom: 0.3em;
            }
        </style>
    </head>
    <body>
        <h1>)" << title << R"(</h1>
    )";
        
        html << html_body;
        html << R"(
    </body>
    </html>
    )";
    
    return html.str();
}

bool MarkdownHandler::read_file(const std::string& path, std::string& content) const
{
    std::ifstream file(path, std::ios::binary);
    if (!file.is_open() || !file.good()) {
        return false;
    }

    std::ostringstream buffer;
    buffer << file.rdbuf();
    content = buffer.str();
    
    file.close();
    return true;
}

std::unique_ptr<RequestHandler> MarkdownHandler::create_handler(const HandlerArguments& args) {
    // Required parameter: root
    auto root_it = args.find("root");
    if (root_it == args.end()) {
        BOOST_LOG_TRIVIAL(error) << "FACTORY: MarkdownHandler missing required 'root' parameter";
        return nullptr;
    }
    
    // Validate root directory exists
    if (!fs::exists(root_it->second)) {
        BOOST_LOG_TRIVIAL(error) << "FACTORY: MarkdownHandler root directory does not exist: " << root_it->second;
        return nullptr;
    }
    
    // Optional parameters
    std::string location = "";
    auto location_it = args.find("location");
    if (location_it != args.end()) {
        location = location_it->second;
    }
    
    std::string default_file = "read_me.md";
    auto default_it = args.find("default_file");
    if (default_it != args.end()) {
        default_file = default_it->second;
    }
    
    BOOST_LOG_TRIVIAL(info) << "FACTORY: Created MarkdownHandler";
    return std::make_unique<MarkdownHandler>(location, root_it->second, default_file);
}