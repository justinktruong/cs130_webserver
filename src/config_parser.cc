// An nginx config file parser.
//
// See:
//   http://wiki.nginx.org/Configuration
//   http://blog.martinfjordvald.com/2010/07/nginx-primer/
//
// How Nginx does it:
//   http://lxr.nginx.org/source/src/core/ngx_conf_file.c

#include <cstdio>
#include <fstream>
#include <iostream>
#include <memory>
#include <stack>
#include <string>
#include <vector>
#include <map>

#include "config_parser.h"
#include "logger.h"

using HandlerArguments = std::map<std::string, std::string>;
using RoutingTable = std::map<std::string, HandlerArguments>;


NginxConfigParser::NginxConfigParser() {};

std::string NginxConfig::ToString(int depth) {
  std::string serialized_config;
  for (const auto& statement : statements_) {
    serialized_config.append(statement->ToString(depth));
  }
  return serialized_config;
}

std::string NginxConfigStatement::ToString(int depth) {
  std::string serialized_statement;
  for (int i = 0; i < depth; ++i) {
    serialized_statement.append("  ");
  }
  for (unsigned int i = 0; i < tokens_.size(); ++i) {
    if (i != 0) {
      serialized_statement.append(" ");
    }
    serialized_statement.append(tokens_[i]);
  }
  if (child_block_.get() != nullptr) {
    serialized_statement.append(" {\n");
    serialized_statement.append(child_block_->ToString(depth + 1));
    for (int i = 0; i < depth; ++i) {
      serialized_statement.append("  ");
    }
    serialized_statement.append("}");
  } else {
    serialized_statement.append(";");
  }
  serialized_statement.append("\n");
  return serialized_statement;
}

const char* NginxConfigParser::TokenTypeAsString(TokenType type) {
  switch (type) {
    case TOKEN_TYPE_START:         return "TOKEN_TYPE_START";
    case TOKEN_TYPE_NORMAL:        return "TOKEN_TYPE_NORMAL";
    case TOKEN_TYPE_START_BLOCK:   return "TOKEN_TYPE_START_BLOCK";
    case TOKEN_TYPE_END_BLOCK:     return "TOKEN_TYPE_END_BLOCK";
    case TOKEN_TYPE_COMMENT:       return "TOKEN_TYPE_COMMENT";
    case TOKEN_TYPE_STATEMENT_END: return "TOKEN_TYPE_STATEMENT_END";
    case TOKEN_TYPE_EOF:           return "TOKEN_TYPE_EOF";
    case TOKEN_TYPE_ERROR:         return "TOKEN_TYPE_ERROR";
    default:                       return "Unknown token type";
  }
}

NginxConfigParser::TokenType NginxConfigParser::ParseToken(std::istream* input,
                                                           std::string* value) {
  TokenParserState state = TOKEN_STATE_INITIAL_WHITESPACE;
  while (input->good()) {
    const char c = input->get();
    if (!input->good()) {
      break;
    }
    switch (state) {
      case TOKEN_STATE_INITIAL_WHITESPACE:
        switch (c) {
          case '{':
            *value = c;
            return TOKEN_TYPE_START_BLOCK;
          case '}':
            *value = c;
            return TOKEN_TYPE_END_BLOCK;
          case '#':
            *value = c;
            state = TOKEN_STATE_TOKEN_TYPE_COMMENT;
            continue;
          case '"':
            *value = c;
            state = TOKEN_STATE_DOUBLE_QUOTE;
            continue;
          case '\'':
            *value = c;
            state = TOKEN_STATE_SINGLE_QUOTE;
            continue;
          case ';':
            *value = c;
            return TOKEN_TYPE_STATEMENT_END;
          case ' ':
          case '\t':
          case '\n':
          case '\r':
            continue;
          default:
            *value += c;
            state = TOKEN_STATE_TOKEN_TYPE_NORMAL;
            continue;
        }
      case TOKEN_STATE_SINGLE_QUOTE:
        *value += c;
        if (c == '\\') {   // allow backeslash escaping in quoted string
          const char c_next = input->get();
          if (!input->good()) return TOKEN_TYPE_ERROR;
          *value += c_next;
          continue;
        } else if (c == '\'') {
          const char c_next = input->get();
          if (!input->good()) return TOKEN_TYPE_ERROR;
          if (c_next != ' ' && c_next != '\t' && c_next != '\n' && c_next != '\r') { // return error if there's no whitespace after a single-quoted string
            return TOKEN_TYPE_ERROR;
          }
          input->unget();
          return TOKEN_TYPE_NORMAL;
        }
        continue;
      case TOKEN_STATE_DOUBLE_QUOTE:
        *value += c;
        if (c == '\\') {    // allow backeslash escaping in quoted string
          const char c_next = input->get();
          if (!input->good()) return TOKEN_TYPE_ERROR;
          *value += c_next;
          continue;
        } else if (c == '"') {
          const char c_next = input->get();
          if (!input->good()) return TOKEN_TYPE_ERROR;
          if (c_next != ' ' && c_next != '\t' && c_next != '\n' && c_next != '\r') {  // return error if there's no whitespace after a double-quoted string
            return TOKEN_TYPE_ERROR;
          }
          input->unget();
          return TOKEN_TYPE_NORMAL;
        }
        continue;
      case TOKEN_STATE_TOKEN_TYPE_COMMENT:
        if (c == '\n' || c == '\r') {
          return TOKEN_TYPE_COMMENT;
        }
        *value += c;
        continue;
      case TOKEN_STATE_TOKEN_TYPE_NORMAL:
        if (c == ' ' || c == '\t' || c == '\n' || c == '\t' ||
            c == ';' || c == '{' || c == '}') {
          input->unget();
          return TOKEN_TYPE_NORMAL;
        }
        *value += c;
        continue;
    }
  }

  // If we get here, we reached the end of the file.
  if (state == TOKEN_STATE_SINGLE_QUOTE ||
      state == TOKEN_STATE_DOUBLE_QUOTE) {
    return TOKEN_TYPE_ERROR;
  }

  return TOKEN_TYPE_EOF;
}

bool NginxConfigParser::Parse(std::istream* config_file, NginxConfig* config) {
  std::stack<NginxConfig*> config_stack;
  config_stack.push(config);
  TokenType last_token_type = TOKEN_TYPE_START;
  TokenType token_type;
  while (true) {
    std::string token;
    token_type = ParseToken(config_file, &token);
    if (token_type == TOKEN_TYPE_ERROR) {
      break;
    }

    if (token_type == TOKEN_TYPE_COMMENT) {
      // Skip comments.
      continue;
    }

    if (token_type == TOKEN_TYPE_START) {
      // Error.
      break;
    } else if (token_type == TOKEN_TYPE_NORMAL) {
      if (last_token_type == TOKEN_TYPE_START ||
          last_token_type == TOKEN_TYPE_STATEMENT_END ||
          last_token_type == TOKEN_TYPE_START_BLOCK ||
          last_token_type == TOKEN_TYPE_END_BLOCK ||
          last_token_type == TOKEN_TYPE_NORMAL) {
        if (last_token_type != TOKEN_TYPE_NORMAL) {
          config_stack.top()->statements_.emplace_back(
              new NginxConfigStatement);
        }
        config_stack.top()->statements_.back().get()->tokens_.push_back(
            token);
      } else {
        // Error.
        break;
      }
    } else if (token_type == TOKEN_TYPE_STATEMENT_END) {
      if (last_token_type != TOKEN_TYPE_NORMAL) {
        // Error.
        break;
      }
    } else if (token_type == TOKEN_TYPE_START_BLOCK) {
      if (last_token_type != TOKEN_TYPE_NORMAL) {
        // Error.
        break;
      }
      NginxConfig* const new_config = new NginxConfig;
      config_stack.top()->statements_.back().get()->child_block_.reset(
          new_config);
      config_stack.push(new_config);
    } else if (token_type == TOKEN_TYPE_END_BLOCK) {
      if (last_token_type != TOKEN_TYPE_STATEMENT_END &&
          last_token_type != TOKEN_TYPE_START_BLOCK && // checks for empty brackets
          last_token_type != TOKEN_TYPE_END_BLOCK) { // checks for nested brackets
        // Error.
        break;
      }
      config_stack.pop();
    } else if (token_type == TOKEN_TYPE_EOF) {
      if (last_token_type != TOKEN_TYPE_STATEMENT_END &&
          last_token_type != TOKEN_TYPE_END_BLOCK && 
          last_token_type != TOKEN_TYPE_START) {  // Checks for empty config
        // Error.
        break;
      }
      BOOST_LOG_TRIVIAL(info) << "Successfully finished parsing config file.";
      return true;
    } else {
      // Error. Unknown token.
      break;
    }
    last_token_type = token_type;
  }

  BOOST_LOG_TRIVIAL(error) << "Bad transition from " << TokenTypeAsString(last_token_type) << " to " <<
          TokenTypeAsString(token_type) << " while parsing config file.";
  return false;
}

bool NginxConfigParser::Parse(const char* file_name, NginxConfig* config) {
  std::ifstream config_file;
  config_file.open(file_name);
  if (!config_file.good()) {
    BOOST_LOG_TRIVIAL(error) << "Failed to open config file: " << file_name;
    return false;
  }

  const bool return_value =
      Parse(dynamic_cast<std::istream*>(&config_file), config);
  config_file.close();
  return return_value;
}

int NginxConfig::GetPort() const {
  for (const auto& statement : statements_) {
    // Check if the statement is a port
    NginxConfig* child_block = statement->child_block_.get();
    if (child_block == nullptr) {
      if (statement->tokens_.size() > 1 && statement->tokens_[0] == "listen") {  // Look for statements that start with listen and have at least 2 tokens
        try {
          return std::stoi(statement->tokens_[1]);  // Look at second token for port number
        } catch (const std::exception&) {
          BOOST_LOG_TRIVIAL(error) << "Invalid port: " << statement->tokens_[1];
          return -1;
        }
      }
    }

    // If there's a child block, look for the port with recursion
    if (child_block != nullptr) {
      int port = statement->child_block_->GetPort();
      if (port != -1) {
        return port;
      }
    }
  }
  return -1;
}

// Function builds a routing table for the Dispatcher to utilize
// Take a config file and creates a map of URL location and it's other parameters
// e.g. {{"/echo", {{"handler", "EchoHandler"}}}
//        {"/static", {{"handler", "StaticHandler"}
//                     {"root", "/foo/bar"}}}}
//      };
// I used ChatGPT to help determine the best way to store the routing table
RoutingTable NginxConfig::buildRoutingTable() const {
  RoutingTable routing_table;
  for (const auto& statement : statements_) {
    if (statement->tokens_.size() == 2 && statement->tokens_[0] == "location") { 
      std::string url = NormalizePrefix(statement->tokens_[1]);

      // Check if there are duplicate serverlets 
      if (routing_table.find(url) != routing_table.end()) {
        throw std::runtime_error("Duplicate location: " + url);
      }

      // Gets the configuration/parameters of the handler
      std::map<std::string, std::string> handler_config;
      // Checks if the configuration has a childblock (required because handler is defined inside)
      if (statement->child_block_ != nullptr) {
        handler_config = statement->child_block_->getHandlerArguments();
      }
      else {
        throw std::runtime_error("No handler configurations found for location: " + url);
      }

      routing_table[url] = handler_config;
    }

    // If there's a child block, use recursion to build a map of the inner block
    if (statement->child_block_ != nullptr) {
      RoutingTable child_table = statement->child_block_->buildRoutingTable();
      routing_table.insert(child_table.begin(), child_table.end());
    }
  }
  return routing_table;
}


std::string NginxConfig::NormalizePrefix(std::string prefix) {
  // Adds '/' to the start of URL if missing
  if (!prefix.empty() && prefix[0] != '/') {
    prefix.insert(prefix.begin(), '/');
  }
  // Remove extra '/' at the end of URL
  while (prefix.size() > 1 && prefix.back() == '/') {
    prefix.pop_back();
  }
  return prefix;
}


// For now, I am assuming inside location nest, configuration is only pair of two values and has no child block inside
HandlerArguments NginxConfig::getHandlerArguments() const {
  HandlerArguments handler_config;
  for (const auto& statement : statements_) {
    if (statement->tokens_.size() == 2) {  
      const std::string& key = statement->tokens_[0];
      const std::string& val = statement->tokens_[1];
      handler_config[key] = val;
    }
    else {
      throw std::runtime_error("Invalid location configuration" + statement->tokens_[0]);
    }
  }

  // Check if the child block is an empty bracket
  if (handler_config.empty()) {
    throw std::runtime_error("No handler configurations found");
  }

  // Check if the child block specifies the handler type
  if (!handler_config.count("handler")) {
    throw std::runtime_error("No handler type specified");
  }

  std::string handler_type = handler_config["handler"];
  
  // Validate SleepHandler configuration
  if (handler_type == "SleepHandler") {
    auto sleep_it = handler_config.find("sleep_seconds");
    if (sleep_it != handler_config.end()) {
      try {
        int sleep_val = std::stoi(sleep_it->second);
        if (sleep_val <= 0) {
          throw std::runtime_error("SleepHandler: sleep_seconds must be a positive integer, got: " + sleep_it->second);
        }
      } catch (const std::invalid_argument&) {
        throw std::runtime_error("SleepHandler: sleep_seconds must be a valid integer, got: " + sleep_it->second);
      } catch (const std::out_of_range&) {
        throw std::runtime_error("SleepHandler: sleep_seconds value out of range: " + sleep_it->second);
      }
    }
    // If sleep_seconds is not specified, that's okay - SleepHandler will use default
  }

  return handler_config;
}