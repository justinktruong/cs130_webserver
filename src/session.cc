#include "session.h"
#include "Dispatcher.h"
#include "RequestHandler.h"
#include "logger.h"
#include <iostream>
#include <boost/bind.hpp>
#include <boost/beast/http.hpp>
#include <boost/beast/core.hpp>
#include <boost/date_time/posix_time/posix_time.hpp>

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
    try
    {
        // Get the remote endpoint
        boost::asio::ip::tcp::endpoint remote_endpoint = socket_.remote_endpoint();

        // Extract the IP address string
        ip_address_ = remote_endpoint.address().to_string();

        // Log an initial message with the captured IP address
        BOOST_LOG_TRIVIAL(info) << "New connection established from IP: " << ip_address_;

        socket_.async_read_some(boost::asio::buffer(data_, max_length),
                                boost::bind(&session::handle_read, this,
                                            boost::asio::placeholders::error,
                                            boost::asio::placeholders::bytes_transferred));
    }
    catch (const boost::system::system_error &e)
    {
        // Handle error if socket is closed before remote_endpoint can be called
        BOOST_LOG_TRIVIAL(warning) << "Could not get remote endpoint: " << e.what();
    }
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
            BOOST_LOG_TRIVIAL(error) << "Malformed request from " << ip_address_ << ": failed to parse request";
            send_400_bad_request_response();
            return;
        }

        if (request_parser.is_done()) {
            // Capture start time immediately after the request is fully parsed, to log latency later
            boost::posix_time::ptime start_time = boost::posix_time::microsec_clock::local_time();
            request_ = request_parser.get();
            auto it = request_.find("X-Forwarded-For");
            if (it != request_.end())
            {
                ip_address_ = it->value();
            }
            
            // Log the incoming request method and target before dispatch
            BOOST_LOG_TRIVIAL(info) << "REQUEST: " << request_.method_string()
                                    << " " << request_.target()
                                    << " from IP: " << ip_address_;
            std::string uri = request_.target();
            auto handler = dispatcher_->BuildHandler(uri);

            // If the dispatcher returns nullptr, one of the handlers was not created because the server config file was set up incorrectly
            if (!handler) {
                BOOST_LOG_TRIVIAL(error) << "Internal Server Error: server configuration file set up inccorectly";
                send_500_internal_server_error_response();
                return;
            }

            response_ = handler->handle_request(request_);

            // Response metric logging
            BOOST_LOG_TRIVIAL(info) << "[ResponseMetrics] "
                      << "handler:" << handler->name() << " "
                      << "path:" << request_.target() << " "
                      << "ip:" << ip_address_ << " "
                      << "response_code:" << response_->result_int();

            // Calculate duration immediately after the handler returns
            boost::posix_time::ptime end_time = boost::posix_time::microsec_clock::local_time();
            boost::posix_time::time_duration duration = end_time - start_time;
            long latency_ms = duration.total_milliseconds();

            // Log the outgoing response status code
            BOOST_LOG_TRIVIAL(info) << "RESPONSE: " << request_.method_string()
                                    << " " << request_.target()
                                    << " -> Status: " << response_->result_int()
                                    << " | Latency: " << latency_ms << "ms"
                                    << " | ReqBodyBytes: " << request_.body().size();

            http::async_write(socket_, *response_,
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
        // Log connection close/error
        BOOST_LOG_TRIVIAL(info) << "Connection closed for IP " << ip_address_ << ": " << error.message();
        delete this;
    }
}

void session::handle_write(const boost::system::error_code& error) 
{
    if (!error) 
    {
        // Log successful response transmission
        BOOST_LOG_TRIVIAL(info) << "Response written successfully to " << ip_address_;

        socket_.async_read_some(boost::asio::buffer(data_, max_length),
        boost::bind(&session::handle_read, this,
        boost::asio::placeholders::error,
        boost::asio::placeholders::bytes_transferred));
    }
    else 
    {
        // Log write error/connection close
        BOOST_LOG_TRIVIAL(warning) << "Write error to " << ip_address_ << ": " << error.message();
        delete this;
    }
}

// Send a 400 bad request response for invalid requests
void session::send_400_bad_request_response() {
    BOOST_LOG_TRIVIAL(warning) << "Sending 400 Bad Request to " << ip_address_;
    
    response_ = std::make_unique<http::response<http::string_body>>();
    response_->version(11);
    response_->result(http::status::bad_request);
    response_->set(http::field::content_type, "text/plain");
    response_->body() = "400 Bad Request: Malformed HTTP request\r\n";
    response_->keep_alive(false);
    response_->prepare_payload();

    http::async_write(socket_, *response_,
        boost::bind(&session::handle_write, this,
        boost::asio::placeholders::error));
}

// Send a 500 Internal Server Error response for malformed requests
void session::send_500_internal_server_error_response() {
    BOOST_LOG_TRIVIAL(warning) << "Sending 500 Internal Server Error to " << ip_address_;
    
    response_ = std::make_unique<http::response<http::string_body>>();
    response_->version(11);
    response_->result(http::status::internal_server_error);
    response_->set(http::field::content_type, "text/plain");
    response_->body() = "500 Internal Server Error\r\n";
    response_->keep_alive(false);
    response_->prepare_payload();

    http::async_write(socket_, *response_,
        boost::bind(&session::handle_write, this,
        boost::asio::placeholders::error));
}
