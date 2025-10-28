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

#include "config_parser.h"
#include "Dispatcher.h"
#include "logger.h"
#include "server.h"

using boost::asio::ip::tcp;

using HandlerConfiguration = std::map<std::string, std::string>;
using RoutingTable = std::map<std::string, HandlerConfiguration>;

// Global pointer to the io_service instance for access in the signal handler
// Note: This must be set ONLY once and used carefully.
boost::asio::io_service *global_io_service = nullptr;

void signal_handler(int signal)
{
  if (signal == SIGINT || signal == SIGTERM)
  {
    BOOST_LOG_TRIVIAL(warning) << "Received signal " << signal << ". Initiating graceful shutdown.";

    // This is the critical change: Stop the io_service
    if (global_io_service)
    {
      global_io_service->stop();
    }
  }
}

void register_signal_handler()
{
  std::signal(SIGINT, signal_handler);
  std::signal(SIGTERM, signal_handler);
}

int main(int argc, char* argv[]) 
{
  // Initialize logging to file and console
  init_logging();
  register_signal_handler();

  try 
  {
    if (argc != 2) 
    {
      BOOST_LOG_TRIVIAL(error) << "Usage: async_tcp_echo_server <port>";
      return 1;
    }

    // Parses config file
    NginxConfigParser config_parser;
    NginxConfig config;
    BOOST_LOG_TRIVIAL(info) << "Parsing config file: " << argv[1];
    config_parser.Parse(argv[1], &config);

    // Grabs port number for config file
    int port = config.GetPort();
    if (port == -1) {
      BOOST_LOG_TRIVIAL(error) << "Invalid port" << std::endl;
      return 1;
    }

    RoutingTable routing_table = config.buildRoutingTable();
    auto dispatcher = std::make_shared<Dispatcher>(routing_table);

    boost::asio::io_service io_service;
    global_io_service = &io_service;
    BOOST_LOG_TRIVIAL(info) << "Starting server on port " << port;
    server s(io_service, port, dispatcher);

    io_service.run();
  }
  
  catch (std::exception &e)
  {
    log_exception(e);
    BOOST_LOG_TRIVIAL(fatal) << "Server crashed due to fatal exception.";
  }
  
  BOOST_LOG_TRIVIAL(info) << "Server shutting down gracefully.";
  boost::log::core::get()->flush();

  return 0;
}
