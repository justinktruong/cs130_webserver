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
#include <thread>
#include <vector>

#include "config_parser.h"
#include "Dispatcher.h"
#include "RequestHandlerFactory.h"
#include "logger.h"
#include "server.h"

#include "EchoHandler.h"
#include "StaticHandler.h"
#include "DefaultHandler.h"
#include "CRUDHandler.h"
#include "HealthHandler.h"
#include "SleepHandler.h"
#include "MarkdownHandler.h"

using boost::asio::ip::tcp;

using HandlerArguments = std::map<std::string, std::string>;
using RoutingTable = std::map<std::string, HandlerArguments>;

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

    // Build Routing Table w/ location URL and map of their arguments
    RoutingTable routing_table = config.buildRoutingTable();

    // Create RequestHandlerFactory and register each handler to factory
    auto factory = RequestHandlerFactory();
    factory.register_factory("EchoHandler", &EchoHandler::create_handler);
    factory.register_factory("StaticHandler", &StaticHandler::create_handler);
    factory.register_factory("DefaultHandler", &DefaultHandler::create_handler);
    factory.register_factory("CRUDHandler", &CRUDHandler::create_handler);
    factory.register_factory("HealthHandler", &HealthHandler::create_handler);
    factory.register_factory("SleepHandler", &SleepHandler::create_handler);
    factory.register_factory("MarkdownHandler", &MarkdownHandler::create_handler);

    // Create Dispatcher

    auto dispatcher = std::make_shared<Dispatcher>(routing_table, factory);

    boost::asio::io_service io_service;
    global_io_service = &io_service;
    BOOST_LOG_TRIVIAL(info) << "Starting server on port " << port;
    server s(io_service, port, dispatcher);

    // Create thread pool for concurrent request handling
    unsigned int num_threads = std::max(2u, std::thread::hardware_concurrency());
    BOOST_LOG_TRIVIAL(info) << "Creating thread pool with " << num_threads << " threads";
    
    std::vector<std::thread> thread_pool;
    
    // Launch worker threads
    for (unsigned int i = 0; i < num_threads; ++i) {
      thread_pool.emplace_back([&io_service, i]() {
        BOOST_LOG_TRIVIAL(info) << "Thread " << i << " started";
        try {
          io_service.run();
        } catch (std::exception& e) {
          BOOST_LOG_TRIVIAL(error) << "Thread " << i << " caught exception: " << e.what();
        }
        BOOST_LOG_TRIVIAL(info) << "Thread " << i << " finished";
      });
    }
    
    // Wait for all threads to complete
    for (auto& thread : thread_pool) {
      if (thread.joinable()) {
        thread.join();
      }
    }
    
    BOOST_LOG_TRIVIAL(info) << "All threads completed";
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
