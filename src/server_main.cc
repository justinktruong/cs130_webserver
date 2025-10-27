//
// async_tcp_echo_server.cpp
// ~~~~~~~~~~~~~~~~~~~~~~~~~
//
// Copyright (c) 2003-2017 Christopher M. Kohlhoff (chris at kohlhoff dot com)
//
// Distributed under the Boost Software License, Version 1.0. (See accompanying
// file LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt)
//

#include <cstdlib>
#include <iostream>
#include <boost/asio.hpp>
#include <fstream>
#include <string>

#include "server.h"
#include "config_parser.h"
#include "Dispatcher.h"

using boost::asio::ip::tcp;

using HandlerConfiguration = std::map<std::string, std::string>;
using RoutingTable = std::map<std::string, HandlerConfiguration>;

int main(int argc, char* argv[]) 
{
  try 
  {
    if (argc != 2) 
    {
      std::cerr << "Usage: async_tcp_echo_server <port>\n";
      return 1;
    }

    // Parses config file
    NginxConfigParser config_parser;
    NginxConfig config;
    config_parser.Parse(argv[1], &config);

    // Grabs port number for config file
    int port = config.GetPort();
    if (port == -1) {
      std::cerr << "Invalid port" << std::endl;
      return 1;
    }

    RoutingTable routing_table = config.buildRoutingTable();
    auto dispatcher = std::make_shared<Dispatcher>(routing_table);

    boost::asio::io_service io_service;
    std::cout << "Starting server on port " << port << std::endl;
    server s(io_service, port, dispatcher);

    io_service.run();
  }
  
  catch (std::exception &e)
  {
    std::cerr << "Exception: " << e.what() << "\n";
  }

  return 0;
}
