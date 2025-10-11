#include <cstdio>
#include <fstream>
#include <iostream>
#include <memory>
#include <stack>
#include <string>
#include <vector>
#include <cctype>

#include "request_parser.h"

bool HTTP_Request_Parser::parse_request(std::istream* input, HTTP_Request* request) {
    std::stack<HTTP_Request> request_stack;

    TokenState state = METHOD_START;

    while(input->good()) {
        const char c = input->get();
        if (!input->good()) {
            break;
        }
        
        switch(state) {
            case METHOD_START:  // Checks if method starts with a valid capitalized letter
                if (std::isupper(c)) { 
                    request->method.push_back(c);
                    state = METHOD_NORMAL;
                    continue;
                } else {
                    return false;
                }
            case METHOD_NORMAL:
                if (c == ' ') {     // If current char is ' ', move onto parsing URI
                    state = URI;
                    continue;
                } else if (std::isupper(c)) {   // Else, continue checking if method contains only capitalized letter
                    request->method.push_back(c);
                    state = METHOD_NORMAL;
                    continue;
                } else {
                    return false;
                }
            case URI:
                if (c == ' ') {     // If current char is ' '
                    if (request->uri.empty()) {     // If URI input is empty, return false
                        return false; 
                    } else {
                        state = VERSION_HTTP;          // else, move onto parsing version
                        continue;
                    }
                } else if (std::iscntrl(static_cast<unsigned char>(c))) {   // If current char is a non-printing character, return false
                    return false;
                } else {
                    request->uri.push_back(c);
                    continue;
                }
            case VERSION_HTTP:     // Checks if version starts with HTTP/
                if (c == 'H') {
                    for (char ch : std::string("TTP/")) {   // After confirming version starts with "H", check if it is followed by "TTP/"
                        const char next = input->get();
                        if (!input->good() || next != ch) {
                            return false;
                        }
                    }
                    state = VERSION_MAJOR_START;
                    continue;
                } else {
                    return false;
                }
            case VERSION_MAJOR_START:     // Parses first major digit of version
                if (std::isdigit(c)) {
                    request->version_major = c - '0';
                    state = VERSION_MAJOR_NORMAL;
                    continue;
                } else {
                    return false;
                }
            case VERSION_MAJOR_NORMAL:  // Parses folowing major digit of version if any
                if (std::isdigit(c)) {
                    request->version_major = request->version_major * 10 + (c - '0');
                    continue;
                } else if (c == '.') {  // If current char is '.', move onto parsing minor version
                    state = VERSION_MINOR_START;
                    continue;
                } else {
                    return false;
                }
            case VERSION_MINOR_START:   // Parses first minor digit of version
                if (std::isdigit(c)) {
                    request->version_minor = c - '0';
                    state = VERSION_MINOR_NORMAL;
                    continue;
                } else {
                    return false;
                }
            case VERSION_MINOR_NORMAL:  // Parses folowing minor digit of version if any
                if (std::isdigit(c)) {
                    request->version_minor = request->version_minor * 10 + (c - '0');
                    continue;
                } else if (c == '\r') {    
                    state = LF;
                    continue;
                } else {
                    return false;
                }
            case LF:
                if (c == '\n') {
                    continue;
                } else {
                    return false;
                }
        }
    }
    return true;
}
