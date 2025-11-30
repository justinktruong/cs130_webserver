#ifndef MARKDOWNHANDLER_H
#define MARKDOWNHANDLER_H

#include "RequestHandler.h"
#include <boost/beast/http.hpp>
#include <string>
#include <map>
#include <memory>

namespace http = boost::beast::http;

class MarkdownHandler : public RequestHandler {
public:
    MarkdownHandler(const std::string& location, const std::string& root_dir, const std::string& default_file);
    
    std::unique_ptr<http::response<http::string_body>> handle_request(const http::request<http::string_body>& request) override;
    static std::unique_ptr<RequestHandler> create_handler(const std::map<std::string, std::string>& args);
    std::string name() const override { return "MarkdownHandler"; }
protected:
    // Markdown processing - returns (html_body, title)
    // Protected for testability
    std::pair<std::string, std::string> markdown_to_html(const std::string& markdown) const;
private:
    std::string location_;
    std::string root_dir_;
    std::string default_file_;
    
    bool read_file(const std::string& path, std::string& content) const;
    std::string wrap_in_template(const std::string& html_body, const std::string& title) const;
};

#endif // MARKDOWNHANDLER_H