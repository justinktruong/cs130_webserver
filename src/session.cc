#include "session.h"
#include <boost/bind.hpp>

using boost::asio::ip::tcp;


session::session(boost::asio::io_service& io_service)
  : socket_(io_service)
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

void session::handle_read(const boost::system::error_code& error,
    size_t bytes_transferred) 
{
    if (!error)
    {
        // Add socket data to buffer
        request_buffer_.append(data_, bytes_transferred);

        // Scan for delimiter
        if (request_buffer_.find("\r\n\r\n") != std::string::npos)
        {
            // We have a complete HTTP request, construct the response here or
            // start an async_write with the response

        response_ = 
            "HTTP/1.1 200 OK\r\n"
            "Content-Type: text/plain\r\n"
            "Content-Length: " + std::to_string(request_buffer_.size()) + "\r\n"
            "\r\n" + 
            request_buffer_;

        boost::asio::async_write(socket_,
            boost::asio::buffer(response_),
            boost::bind(&session::handle_write, this,
            boost::asio::placeholders::error));

        }
        else
        {
            // Delimiter not found, keep reading data
            socket_.async_read_some(boost::asio::buffer(data_, max_length),
                boost::bind(&session::handle_read, this,
                boost::asio::placeholders::error,
                boost::asio::placeholders::bytes_transferred));
        }
    }
    else
    {
        delete this;
    }
}

void session::session::handle_write(const boost::system::error_code& error) 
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