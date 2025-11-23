#ifndef SESSION_H
#define SESSION_H

#include "Dispatcher.h"
#include "RequestHandler.h"
#include <boost/asio.hpp>
#include <boost/beast/http.hpp>
#include <boost/beast/core.hpp>
#include <string>

using boost::asio::ip::tcp;

namespace http = boost::beast::http;

class session
{
public:
  session(boost::asio::io_service& io_service, std::shared_ptr<const Dispatcher> dispatcher);
  tcp::socket& socket();
  void start();

protected:
  void handle_read(const boost::system::error_code& error, size_t bytes_transferred);
  void handle_write(const boost::system::error_code& error);

private:
  tcp::socket socket_;
  enum { max_length = 1024 };
  char data_[max_length];
  // Store the IP address of the connected client to log with each request
  std::string ip_address_;

  boost::beast::flat_buffer buffer_;
  http::request<http::string_body> request_; 
  std::unique_ptr<http::response<http::string_body>> response_;
  std::shared_ptr<const Dispatcher> dispatcher_;
  void send_400_bad_request_response();
  void send_500_internal_server_error_response();
};

#endif // SESSION_H  