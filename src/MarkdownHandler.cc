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

    // If path ends with a slash and is not the root location, remove it
    if (url_path.size() > 1 && url_path.back() == '/')
    {
        url_path.pop_back();
    }

    // If empty or ends with /, use default file (This now only handles '/')
    if (url_path.empty())
    { // Changed from '|| url_path.back() == '/'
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
- Supports fenced code blocks (``` ... ```)
- Supports inline code (`code`)
- Supports bold (**bold**) and italic (*italic*)
- Supports links ([text](url))
- Supports ordered (1. ...) and unordered (- / * ...) lists
*/
std::pair<std::string, std::string> MarkdownHandler::markdown_to_html(const std::string& markdown) const
{
    std::ostringstream html;
    std::string title = "Documentation"; // Default title
    std::istringstream stream(markdown);
    std::string line;

    html << "<div class=\"markdown-content\">\n";

    bool in_code_block = false;

    struct ListState {
        bool ordered;
        int indent;
    };
    std::vector<ListState> list_stack;

    auto count_indent = [](const std::string &s) {
        int count = 0;
        while (count < (int)s.size() && (s[count] == ' ' || s[count] == '\t')) count++;
        return count;
    };

    while (std::getline(stream, line)) {
        // Trim trailing whitespace
        line.erase(line.find_last_not_of(" \t\r\n") + 1);

        int indent = count_indent(line);
        std::string trimmed = line.substr(indent);

        if (trimmed.empty()) {
            // Close open lists on blank line
            while (!list_stack.empty()) {
                html << (list_stack.back().ordered ? "</ol>\n" : "</ul>\n");
                list_stack.pop_back();
            }
            continue;
        }

        // Fenced code blocks
        if (trimmed.size() >= 3 && trimmed.substr(0, 3) == "```") {
            if (!in_code_block) {
                html << "<pre><code>\n";
                in_code_block = true;
            } else {
                html << "</code></pre>\n";
                in_code_block = false;
            }
            continue;
        }

        // Skip parsing within a code block
        if (in_code_block) {
            html << line << "\n";
            continue;
        }

        // Headings
        if (!trimmed.empty() && trimmed[0] == '#') {
            size_t level = 0;
            while (level < trimmed.size() && trimmed[level] == '#' && level < 6) ++level;
            if (level < trimmed.size() && trimmed[level] == ' ') {
                std::string heading_text = trimmed.substr(level);
                heading_text.erase(0, heading_text.find_first_not_of(" \t"));
                if (level == 1 && title == "Documentation") title = heading_text;
                // Close all open lists before heading
                while (!list_stack.empty()) {
                    html << (list_stack.back().ordered ? "</ol>\n" : "</ul>\n");
                    list_stack.pop_back();
                }
                html << "<h" << level << ">" << heading_text << "</h" << level << ">\n";
                continue;
            }
        }

        // Detect list type
        bool is_ul = false, is_ol = false;
        size_t marker_len = 0;

        if (!trimmed.empty()) {
            if ((trimmed[0] == '-' || trimmed[0] == '*') && trimmed.size() > 1 && trimmed[1] == ' ') {
                is_ul = true;
                marker_len = 2;
            } else if (isdigit(static_cast<unsigned char>(trimmed[0]))) {
                size_t dot = trimmed.find('.');
                if (dot != std::string::npos && dot + 1 < trimmed.size() && trimmed[dot + 1] == ' ') {
                    is_ol = true;
                    marker_len = dot + 2;
                }
            }
        }

        if (is_ul || is_ol) {
            // Close lists that are deeper than current indent
            while (!list_stack.empty() && indent < list_stack.back().indent) {
                html << (list_stack.back().ordered ? "</ol>\n" : "</ul>\n");
                list_stack.pop_back();
            }

            // Open new list level if needed
            if (list_stack.empty() || indent > list_stack.back().indent) {
                html << (is_ol ? "<ol>\n" : "<ul>\n");
                list_stack.push_back({is_ol, indent});
            }
            // Same indent but list type changed → close + reopen
            else if (list_stack.back().indent == indent && list_stack.back().ordered != is_ol) {
                html << (list_stack.back().ordered ? "</ol>\n" : "</ul>\n");
                list_stack.pop_back();
                html << (is_ol ? "<ol>\n" : "<ul>\n");
                list_stack.push_back({is_ol, indent});
            }

            html << "<li>" << trimmed.substr(marker_len) << "</li>\n";
            continue;
        }

        // Not a list — close all open lists
        while (!list_stack.empty()) {
            html << (list_stack.back().ordered ? "</ol>\n" : "</ul>\n");
            list_stack.pop_back();
        }

        // Inline formatting
        std::string processed = trimmed;

        // --- Inline code, bold, italic, links --- (keep your existing logic)
        size_t pos = 0;
        std::vector<std::pair<size_t, size_t>> code_spans;

        while ((pos = processed.find('`', pos)) != std::string::npos) {
            size_t end = processed.find('`', pos + 1);
            if (end == std::string::npos) break;
            code_spans.push_back({pos, end});
            pos = end + 1;
        }
        for (int i = (int)code_spans.size() - 1; i >= 0; --i) {
            auto [start, end] = code_spans[i];
            std::string inner = processed.substr(start + 1, end - start - 1);
            processed.replace(start, end - start + 1, "<code>" + inner + "</code>");
        }

        auto inside_code = [&](size_t idx) {
            for (auto &s : code_spans) {
                if (idx >= s.first && idx <= s.second + 7) return true;
            }
            return false;
        };

        // Bold (**text**)
        pos = 0;
        while ((pos = processed.find("**", pos)) != std::string::npos) {
            if (inside_code(pos)) { pos += 2; continue; }
            size_t end = processed.find("**", pos + 2);
            if (end == std::string::npos) break;
            if (inside_code(end)) { pos += 2; continue; }
            std::string inner = processed.substr(pos + 2, end - pos - 2);
            processed.replace(pos, end - pos + 2, "<strong>" + inner + "</strong>");
            pos += 17 + inner.size();
        }

        // Italic (*text*)
        pos = 0;
        while ((pos = processed.find('*', pos)) != std::string::npos) {
            if (pos + 1 < processed.size() && processed[pos + 1] == '*') { pos += 2; continue; }
            if (inside_code(pos)) { pos++; continue; }
            size_t end = processed.find('*', pos + 1);
            if (end == std::string::npos) break;
            if (inside_code(end)) { pos++; continue; }
            std::string inner = processed.substr(pos + 1, end - pos - 1);
            processed.replace(pos, end - pos + 1, "<em>" + inner + "</em>");
            pos += 9 + inner.size();
        }

        // Links [text](url)
        pos = 0;
        while ((pos = processed.find('[', pos)) != std::string::npos) {
            if (inside_code(pos)) { pos++; continue; }
            size_t close = processed.find(']', pos);
            size_t open_p = processed.find('(', close);
            size_t close_p = processed.find(')', open_p);
            if (close != std::string::npos && open_p == close + 1 && close_p != std::string::npos) {
                std::string text = processed.substr(pos + 1, close - pos - 1);
                std::string url = processed.substr(open_p + 1, close_p - open_p - 1);
                processed.replace(pos, close_p - pos + 1, "<a href=\"" + url + "\">" + text + "</a>");
                pos++;
            } else break;
        }

        html << "<p>" << processed << "</p>\n";
    }

    // Close any remaining open lists
    while (!list_stack.empty()) {
        html << (list_stack.back().ordered ? "</ol>\n" : "</ul>\n");
        list_stack.pop_back();
    }

    if (in_code_block) html << "</code></pre>\n";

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
    )";
        // Insert markdown-generated HTML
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