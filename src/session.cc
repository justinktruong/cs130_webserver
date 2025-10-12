#include "session.h"
#include "request_processor.h"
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

void session::handle_read(const boost::system::error_code& error, size_t bytes_transferred) 
{
    if (!error)
    {
        ReadResult result = process_request_data(request_buffer_, data_, bytes_transferred);
        request_buffer_ = result.updated_buffer;

        if (result.request_complete)
        {
            response_ = result.response;

            boost::asio::async_write(socket_,
                boost::asio::buffer(response_),
                boost::bind(&session::handle_write, this,
                boost::asio::placeholders::error));
        }
        else
        {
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