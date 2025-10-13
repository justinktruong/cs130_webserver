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

using boost::asio::ip::tcp;

int main(int argc, char *argv[])
{
  try
  {
    if (argc != 2)
    {
      std::cerr << "Usage: async_tcp_echo_server <config_file>\n";
      return 1;
    }

    std::ifstream config(argv[1]);
    if (!config)
    {
      std::cerr << "Could not open config file: " << argv[1] << "\n";
      return 1;
    }

    int port = 0;
    std::string line;
    while (std::getline(config, line))
    {
      if (line.find("port=") == 0)
      {
        port = std::stoi(line.substr(5));
        break;
      }
    }
    if (port == 0)
    {
      std::cerr << "Port not specified in config file.\n";
      return 1;
    }

    boost::asio::io_service io_service;
    std::cout << "Starting server on port " << port << std::endl;
    server s(io_service, port);

    io_service.run();
  }

  catch (std::exception &e)
  {
    std::cerr << "Exception: " << e.what() << "\n";
  }

  return 0;
}
