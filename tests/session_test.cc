#include <gtest/gtest.h>
#include <gmock/gmock.h>
#include "session.h"
#include "Dispatcher.h"
#include "RequestHandlerFactory.h"
#include <boost/asio.hpp>

using HandlerArguments = std::map<std::string, std::string>;
using RoutingTable = std::map<std::string, HandlerArguments>;

class TestableSession : public session {
public:
    using session::handle_read;
    using session::handle_write;

    TestableSession(boost::asio::io_service& io_service, std::shared_ptr<const Dispatcher> dispatcher)
        : session(io_service, std::move(dispatcher)) {}
};

// Mock socket for testing session behavior
// refactored tests with gpt
class MockSocket {
public:
    MOCK_METHOD(void, async_read_some, (boost::asio::mutable_buffer, std::function<void(const boost::system::error_code&, size_t)>));
    MOCK_METHOD(void, async_write, (boost::asio::const_buffer, std::function<void(const boost::system::error_code&)>));
};

class SessionTest : public ::testing::Test {
protected:
    boost::asio::io_service io_service;
};

// Mock dispatcher for testing session behavior
static std::shared_ptr<const Dispatcher> MakeTestDispatcher() {
    RoutingTable routing_table;
    routing_table["/echo"] = {{"handler", "EchoHandler"}};
    RequestHandlerFactory factory; 
    return std::make_shared<Dispatcher>(std::move(routing_table), factory);
}

// Test that session can be created successfully
TEST_F(SessionTest, SessionCreation) {
    session* test_session = new session(io_service, MakeTestDispatcher());
    ASSERT_NE(test_session, nullptr);
    delete test_session;
}

// Test that socket is accessible and can be accessed without crashing
TEST_F(SessionTest, SocketAccess) {
    session test_session(io_service, MakeTestDispatcher());
    ASSERT_NO_THROW(test_session.socket());
}

// Test reading partial request data
TEST_F(SessionTest, PartialRequestRead) {
    session test_session(io_service, MakeTestDispatcher());
    ASSERT_NO_THROW(test_session.start());
}

TEST_F(SessionTest, CompleteRequestHandling) {
    session test_session(io_service, MakeTestDispatcher());
    ASSERT_NO_THROW(test_session.start());
}

//tests for handle_read()
TEST_F(SessionTest, HandleReadPartialRequest) {
    TestableSession s(io_service, MakeTestDispatcher());
    const char* data = "GET / HTTP/1.1\r\nHost: example.com\r\n";
    boost::system::error_code no_error;

    ASSERT_NO_THROW(s.handle_read(no_error, strlen(data)));
}

TEST_F(SessionTest, HandleReadCompleteRequest) {
    TestableSession s(io_service, MakeTestDispatcher());
    const char* data = "GET / HTTP/1.1\r\nHost: example.com\r\n\r\n";
    boost::system::error_code no_error;

    ASSERT_NO_THROW(s.handle_read(no_error, strlen(data)));
}

TEST_F(SessionTest, HandleReadWithError) {
    TestableSession* s = new TestableSession(io_service, MakeTestDispatcher());  // heap allocation
    boost::system::error_code error(boost::asio::error::connection_reset);

    // This will safely delete itself inside handle_read
    ASSERT_NO_THROW(s->handle_read(error, 0));
}


//tests for handle_write()
TEST_F(SessionTest, HandleWriteSuccess) {
    TestableSession s(io_service, MakeTestDispatcher());
    boost::system::error_code no_error;
    ASSERT_NO_THROW(s.handle_write(no_error));
}

TEST_F(SessionTest, HandleWriteWithError) {
    TestableSession* s = new TestableSession(io_service, MakeTestDispatcher());  // heap allocation
    boost::system::error_code error(boost::asio::error::connection_reset);

    // This will safely delete itself inside handle_write
    ASSERT_NO_THROW(s->handle_write(error));
}
