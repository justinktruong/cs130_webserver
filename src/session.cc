#include "session.h"
#include "Dispatcher.h"
#include "RequestHandler.h"
#include <iostream>
#include <boost/bind.hpp>
#include <boost/beast/http.hpp>
#include <boost/beast/core.hpp>

using boost::asio::ip::tcp;

namespace http = boost::beast::http;

session::session(boost::asio::io_service& io_service, std::shared_ptr<const Dispatcher> dispatcher)
  : socket_(io_service), dispatcher_(std::move(dispatcher))
{}

tcp::socket& session::socket() 
{
    return socket_;
}

void session::start() 
{
    socket_.async_read_some(boost::asio::buffer(data_, max_length),
        boost::bind(&session::handle_read, this,
          boost::asio::placeholders::error,
          boost::asio::placeholders::bytes_transferred));
}

// Used ChatGPT to figure out how to use the Boost.Beast library to parse requests
void session::handle_read(const boost::system::error_code& error, size_t bytes_transferred) {
    if (!error) {
        // Store received data into buffer
        buffer_.commit(boost::asio::buffer_copy(
                        buffer_.prepare(bytes_transferred),
                        boost::asio::buffer(data_, bytes_transferred)));
        
        // Parse an HTTP request from the buffer
        http::request_parser<http::string_body> request_parser;
        request_parser.eager(true);    // reads the full request with body
        boost::system::error_code parser_error;
        request_parser.put(buffer_.data(), parser_error);
        
        // Send 400 Bad Request Response on invalid requests
        if (parser_error) {
            std::cerr << "Failed to parse request" << std::endl;
            send_400_bad_request_response();
            return;
        }

        if (request_parser.is_done()) {
                request_ = request_parser.get(); 
                std::string uri = request_.target();
                auto handler = dispatcher_->BuildHandler(uri);
                // If handler is nullptr, then request is not configured in config file 
                if (!handler) {
                    send_400_bad_request_response();
                    return;
                }
                response_ = handler->handle_request(request_);
                http::async_write(socket_, response_,
                    boost::bind(&session::handle_write, this,
                    boost::asio::placeholders::error));
        }
        else {
            socket_.async_read_some(boost::asio::buffer(data_, max_length),
                boost::bind(&session::handle_read, this,
                boost::asio::placeholders::error,
                boost::asio::placeholders::bytes_transferred));
        }
    }
    else {
        delete this;
    }
}

void session::handle_write(const boost::system::error_code& error) 
{
    if (!error) 
    {
        socket_.async_read_some(boost::asio::buffer(data_, max_length),
        boost::bind(&session::handle_read, this,
        boost::asio::placeholders::error,
        boost::asio::placeholders::bytes_transferred));
    }
    else 
    {
        delete this;
    }
}

// Send a 400 bad request response for invalid requests
void session::send_400_bad_request_response() {
    response_.version(11);
    response_.result(http::status::bad_request);
    response_.set(http::field::content_type, "text/plain");
    response_.body() = "400 Bad Request\r\n";
    response_.keep_alive(false); 
    response_.prepare_payload();
    http::async_write(socket_, response_,
                boost::bind(&session::handle_write, this,
                boost::asio::placeholders::error));
}
