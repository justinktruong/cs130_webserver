#ifndef REQUEST_PARSER_H
#define REQUEST_PARSER_H

#include <iostream>
#include <memory>
#include <string>
#include <vector>

struct HTTP_Request {
    std::string method;
    std::string uri;
    int version_major;
    int version_minor;

};

class HTTP_Request_Parser {
    public:
        HTTP_Request_Parser() {};

        bool parse_request(std::istream* input, HTTP_Request* request);     // Parses requets and stores values into the struct HTTP_Request

    private:
        enum TokenState {
            METHOD_START = 0,
            METHOD_NORMAL = 1,
            URI = 2,
            VERSION_HTTP = 3,
            VERSION_SLASH = 4,
            VERSION_MAJOR_START = 5,
            VERSION_MAJOR_NORMAL = 6,
            VERSION_MINOR_START = 7,
            VERSION_MINOR_NORMAL = 8,
            LF = 9
        };

};

#endif // REQUEST_PARSER_H