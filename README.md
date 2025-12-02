# Component Overview

RequestHandler & Subclasses: Define how specific requests are processed. Currently, we define an EchoHandler, StaticHandler, DefaultHandler (for 404 Not Found responses), CRUDHandler, HealthHandler, SleepHandler, and MarkdownHandler (to render Markdown files (.md) as HTML).

Dispatcher: Determines the correct handler for each URI using prefix matching.

RequestHandlerFactory: Instantiates handlers based on configuration.

Server & Session: Handle incoming TCP connections and manage HTTP message lifecycle.

Config Parser: Reads Nginx-style configuration files to build routing tables.

Logger: Provides structured logging for debugging and monitoring.

# How to build, test, and run

Navigate to the root directory then run the following commands

Building
```
cmake ..
make
```

Testing
```
make test
```

Running
```
./build/bin/webserver config/server.conf.in
```

# How to Add a Request Handler (Formatted/Revised by GPT)

To add a new request handler, follow these steps. This template ensures your handler works with the dispatcher and the request handler factory.

1. Create the Handler Header

Create a new file under include/, for example, MyHandler.h:

```
#pragma once
#include "RequestHandler.h"
#include <boost/beast/http.hpp>
#include <memory>
#include <string>
#include <map>

namespace http = boost::beast::http;
using HandlerArguments = std::map<std::string, std::string>;

class MyHandler : public RequestHandler {
public:
    explicit MyHandler(const HandlerArguments& args);

    // Declare the override in the header
    std::unique_ptr<http::response<http::string_body>> handle_request(
        const http::request<http::string_body>& request) override;

    static std::unique_ptr<RequestHandler> create_handler(const HandlerArguments& args);

private:
    HandlerArguments args_;
};
```

Then define the handle_request implementation in the implementation file
```
#include "MyHandler.h"

MyHandler::MyHandler(const HandlerArguments& args) : args_(args) {}

std::unique_ptr<http::response<http::string_body>> MyHandler::handle_request(
    const http::request<http::string_body>& request)
{
    auto res = std::make_unique<http::response<http::string_body>>(
        http::status::ok, request.version()
    );

    res->set(http::field::content_type, "text/plain");
    res->body() = "Hello from MyHandler!";
    res->prepare_payload();

    return res;
}

std::unique_ptr<RequestHandler> MyHandler::create_handler(const HandlerArguments& args) {
    return std::make_unique<MyHandler>(args);
}
```

2. Update the RequestHandlerFactory

In your test setup or initialization code:

```
RequestHandlerFactory factory;
factory.register_factory("MyHandler", &MyHandler::create_handler);
```

Now the dispatcher can create MyHandler instances when the config specifies it.

3. Update the Server Configuration

In your Nginx-style config file (e.g., server.conf), add the following code within the server block, replacing the url and handler name:

```
location /myhandler {
    handler MyHandler;
}
```

Requests to /myhandler will now be routed to your handler. See the **Configuration Guide** section for more details such as example configurations and other possible arguments.

4. (Optional) Add Tests

Create a test in tests/ similar to echo_handler_test.cc or request_handler_factory_test.cc:

```
TEST_F(RequestHandlerFactoryTest, CreatesMyHandler) {
    HandlerArguments args;
    auto handler = factory.get_handler("MyHandler", args);
    ASSERT_NE(handler, nullptr);

    auto* mh = dynamic_cast<MyHandler*>(handler.get());
    ASSERT_NE(mh, nullptr);

    http::request<http::string_body> req{http::verb::get, "/my", 11};
    auto res = handler->handle_request(req);
    EXPECT_EQ(res->result(), http::status::ok);
    EXPECT_EQ(res->body(), "Hello from MyHandler!");
}
```

# Configuration Guide

The server's behavior and routing are controlled by an Nginx-style configuration file. This file defines the listening port and establishes the mapping between incoming URI prefixes and the Request Handlers responsible for processing those requests.

## Core Syntax and Directives

The configuration follows a block structure, starting with the `server` block and containing one or more `location` blocks. Every directive must be terminated with a semicolon (`;`).

The format expected is as below:

```
server {
    listen <port>;
    location <uri_prefix> {
        handler <HandlerName>;
        root <path>;
    }
}
```

## Handler-Specific Arguments

Certain handlers require or accept specific arguments within their location block to customize their behavior:

- **StaticHandler** requires `root`.
- **MarkdownHandler** requires `root` and custom `default_file`.
- **CRUDHandler** requires custom `data_path`.
- **SleepHandler** requires custom `sleep_seconds`.
- **EchoHandler**, **HealthHandler**, and **DefaultHandler** do not require specific arguments.

Here is an example configuration:
server {
    listen 80;

    location / { 
        handler DefaultHandler;
    }

    location /echo { 
        handler EchoHandler;
    }

    location /health {
        handler HealthHandler;
    }

    location /static {
        handler StaticHandler;
        root ./files;
    }

    location /static1 {
        handler StaticHandler;
        root ./files1;
    }

    location /sleep {
        handler SleepHandler;
        sleep_seconds 5;
    }

    location /api { 
        handler CRUDHandler;
        data_path ./mnt/storage/crud;
    }

    location /markdown {
        handler MarkdownHandler;
        root ./markdown_files;
        default_file read_me.md; 
    }

}