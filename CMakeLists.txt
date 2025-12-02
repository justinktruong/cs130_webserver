cmake_minimum_required(VERSION 3.10.0)
project(minion)

# Make sure developers do not run cmake in the main project directory, to keep
# build artifacts from becoming clutter
if (${CMAKE_SOURCE_DIR} STREQUAL ${CMAKE_BINARY_DIR})
    message(FATAL_ERROR "In-source builds not allowed.
    Please make a new directory (called a build directory) and run CMake from there.
    You may need to remove CMakeCache.txt." )
endif()

# Turn on debug builds if we are building in a devel shell
if (CMAKE_BUILD_TYPE STREQUAL "" AND "$ENV{DEVEL_SHELL}" STREQUAL "1")
    message(STATUS "Setting debug build type by default in devel shell")
    set(CMAKE_BUILD_TYPE Debug)
endif()

# Output binaries to a sub directory "bin"
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# Enable cmake testing
include(CTest)
enable_testing()

# Enable GoogleTest
include(GoogleTest)
add_subdirectory(/usr/src/googletest googletest)

# Enable Boost
# Use static libraries so binaries can be deployed without a full boost install
set(Boost_USE_STATIC_LIBS ON)
find_package(Boost 1.50 REQUIRED COMPONENTS system log_setup log regex date_time)
message(STATUS "Boost version: ${Boost_VERSION}")

include_directories(include)

# Update name and srcs
add_library(server src/server.cc)
add_library(session src/session.cc)
add_library(config_parser src/config_parser.cc)
add_library(dispatcher src/Dispatcher.cc)
add_library(echo_handler src/EchoHandler.cc)
add_library(static_handler src/StaticHandler.cc)
add_library(default_handler src/DefaultHandler.cc)
add_library(logger src/logger.cc)
add_library(request_handler_factory src/RequestHandlerFactory.cc)
add_library(crud_handler src/CRUDHandler.cc)
add_library(health_handler src/HealthHandler.cc)
add_library(sleep_handler src/SleepHandler.cc)
add_library(markdown_handler src/MarkdownHandler.cc)

# Update executable name, srcs, and deps
add_executable(webserver src/server_main.cc)
target_link_libraries(webserver server session config_parser dispatcher echo_handler static_handler default_handler request_handler_factory crud_handler health_handler sleep_handler markdown_handler logger
    Boost::system Boost::log_setup Boost::log Boost::regex Boost::date_time)
target_link_libraries(session dispatcher echo_handler static_handler default_handler sleep_handler markdown_handler logger
    Boost::system Boost::log_setup Boost::log Boost::regex Boost::date_time)
target_link_libraries(server dispatcher session logger 
    Boost::system Boost::log_setup Boost::log Boost::regex Boost::date_time)
target_link_libraries(dispatcher echo_handler static_handler default_handler request_handler_factory crud_handler sleep_handler markdown_handler config_parser logger
    Boost::system Boost::log_setup Boost::log Boost::regex Boost::date_time)

# Update test executable name, srcs, and deps
add_executable(config_parser_test tests/config_parser_test.cc)
target_link_libraries(config_parser_test config_parser gtest_main logger Boost::log_setup Boost::log)
add_executable(server_test tests/server_test.cc)
target_link_libraries(server_test server gtest_main)
add_executable(session_test tests/session_test.cc)
target_link_libraries(session_test session gtest_main logger Boost::log_setup Boost::log)
add_executable(echo_handler_test tests/echo_handler_test.cc)
target_link_libraries(echo_handler_test echo_handler gtest_main logger Boost::log_setup Boost::log)
add_executable(dispatcher_test tests/dispatcher_test.cc)
target_link_libraries(dispatcher_test dispatcher echo_handler static_handler default_handler gtest_main logger Boost::log_setup Boost::log)
add_executable(static_handler_test tests/static_handler_test.cc)
target_link_libraries(static_handler_test static_handler gtest_main logger Boost::log_setup Boost::log)
add_executable(default_handler_test tests/default_handler_test.cc)
target_link_libraries(default_handler_test default_handler gtest_main logger Boost::log_setup Boost::log)
add_executable(request_handler_factory_test tests/request_handler_factory_test.cc)
target_link_libraries(request_handler_factory_test request_handler_factory default_handler gtest_main logger Boost::log_setup Boost::log)
add_executable(crud_handler_test tests/crud_handler_test.cc)
target_link_libraries(crud_handler_test crud_handler gtest_main logger Boost::log_setup Boost::log)
target_include_directories(crud_handler_test PRIVATE tests/include)
add_executable(health_handler_test tests/health_handler_test.cc)
target_link_libraries(health_handler_test health_handler gtest_main logger Boost::log_setup Boost::log)
add_executable(sleep_handler_test tests/sleep_handler_test.cc)
target_link_libraries(sleep_handler_test sleep_handler gtest_main logger Boost::log_setup Boost::log)
add_executable(markdown_handler_test tests/markdown_handler_test.cc)
target_link_libraries(markdown_handler_test markdown_handler gtest_main logger Boost::log_setup Boost::log)

# Update with test binary
gtest_discover_tests(config_parser_test WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/tests)
gtest_discover_tests(server_test WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/tests)
gtest_discover_tests(session_test WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/tests)
gtest_discover_tests(echo_handler_test WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/tests)
gtest_discover_tests(dispatcher_test WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/tests)
gtest_discover_tests(static_handler_test WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/tests)
gtest_discover_tests(default_handler_test WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/tests)
gtest_discover_tests(request_handler_factory_test WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/tests)
gtest_discover_tests(crud_handler_test WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/tests)
gtest_discover_tests(health_handler_test WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/tests)
gtest_discover_tests(sleep_handler_test WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/tests)
gtest_discover_tests(markdown_handler_test WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/tests)


add_test(
    NAME integration_test
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tests/integration_test.sh
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
)

add_test(
    NAME static_integration_test
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tests/static_integration_test.sh
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
)

add_test(
    NAME crud_integration_test
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tests/crud_integration_test.sh
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
)

add_test(
    NAME multithread_integration_test
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tests/multithread_integration_test.sh
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
)

add_test(
    NAME markdown_integration_test
    COMMAND bash ${CMAKE_CURRENT_SOURCE_DIR}/tests/markdown_integration_test.sh
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
)

# Configure server.conf
set(PORT 80)
configure_file(
  ${CMAKE_SOURCE_DIR}/config/server.conf.in
  ${CMAKE_BINARY_DIR}/server.conf
  @ONLY
)

# Update with target/test targets
include(cmake/CodeCoverageReportConfig.cmake)
generate_coverage_report(
    TARGETS webserver config_parser server session echo_handler dispatcher static_handler default_handler request_handler_factory crud_handler health_handler sleep_handler markdown_handler
    TESTS config_parser_test server_test session_test echo_handler_test dispatcher_test static_handler_test default_handler_test request_handler_factory_test crud_handler_test health_handler_test sleep_handler_test markdown_handler_test
)
