#ifndef SESSION_H
#define SESSION_H

#include <boost/asio.hpp>
#include <string>

using boost::asio::ip::tcp;

class session
{
public:
  session(boost::asio::io_service& io_service);
  tcp::socket& socket();
  void start();

private:
  std::string request_buffer_;
  std::string response_;
  void handle_read(const boost::system::error_code& error,
      size_t bytes_transferred);

  void handle_write(const boost::system::error_code& error);

  tcp::socket socket_;
  enum { max_length = 1024 };
  char data_[max_length];
};

#endif // SESSION_H  