#include <gtest/gtest.h>
#include "server.h"
#include "Dispatcher.h"
#include "RequestHandlerFactory.h"
#include <boost/asio.hpp>
#include <thread>
#include <chrono>

using HandlerConfiguration = std::map<std::string, std::string>;
using RoutingTable = std::map<std::string, HandlerConfiguration>;

// Subclass to access private methods for testing
class TestableServer : public server {
public:
    TestableServer(boost::asio::io_service& io, short port, std::shared_ptr<const Dispatcher> dispatcher)
        : server(io, port, std::move(dispatcher)) {}

    // Expose private methods
    using server::start_accept;
    using server::handle_accept;
};

class ServerTest : public ::testing::Test {
protected:
    boost::asio::io_service io_service;
};

// Mock dispatcher for testing server behavior
static std::shared_ptr<const Dispatcher> MakeTestDispatcher() {
    RoutingTable routing_table;
    routing_table["/echo"] = {{"handler", "EchoHandler"}};
    RequestHandlerFactory factory; 
    return std::make_shared<Dispatcher>(std::move(routing_table), factory);
}

// Test server construction with valid port
TEST_F(ServerTest, ServerCreationValidPort) {
    ASSERT_NO_THROW({
        server test_server(io_service, 8080, MakeTestDispatcher());
    });
}

// Test server construction with different common ports
TEST_F(ServerTest, ServerCreationDifferentPorts) {
    ASSERT_NO_THROW({
        server test_server1(io_service, 8081, MakeTestDispatcher());
    });
    
    ASSERT_NO_THROW({
        server test_server2(io_service, 8082, MakeTestDispatcher());
    });
}

// Test server construction with high port numbers
TEST_F(ServerTest, ServerCreationHighPort) {
    ASSERT_NO_THROW({
        server test_server(io_service, 65000, MakeTestDispatcher());
    });
}

// Test that server can be destroyed properly
TEST_F(ServerTest, ServerDestruction) {
    server* test_server = new server(io_service, 8083, MakeTestDispatcher());
    ASSERT_NO_THROW(delete test_server);
}

// Test server with port 0 (OS assigns available port)
TEST_F(ServerTest, ServerWithOSAssignedPort) {
    ASSERT_NO_THROW({
        server test_server(io_service, 0, MakeTestDispatcher());
    });
}

// Test multiple servers can coexist on different ports
TEST_F(ServerTest, MultipleServersOnDifferentPorts) {
    ASSERT_NO_THROW({
        server test_server1(io_service, 8084, MakeTestDispatcher());
        server test_server2(io_service, 8085, MakeTestDispatcher());
        // Both should coexist without issues
    });
}

// Test that creating server on same port twice fails appropriately
TEST_F(ServerTest, CannotBindSamePortTwice) {
    server test_server1(io_service, 8086, MakeTestDispatcher());
    
    // Attempting to bind to the same port should throw
    EXPECT_THROW({
        server test_server2(io_service, 8086, MakeTestDispatcher());
    }, boost::system::system_error);
}

// Test server with io_service that can be run briefly
TEST_F(ServerTest, ServerWithRunningIOService) {
    server test_server(io_service, 8087, MakeTestDispatcher());
    
    // Run io_service in a separate thread briefly
    std::thread io_thread([this]() {
        // Run for a very short time
        io_service.run_for(std::chrono::milliseconds(100));
    });
    
    // Wait for thread to complete
    io_thread.join();
    
    // Server should still be valid
    SUCCEED();
}

// Test that server accepts io_service by reference correctly
TEST_F(ServerTest, IOServiceReference) {
    boost::asio::io_service local_io_service;
    
    ASSERT_NO_THROW({
        server test_server(local_io_service, 8088, MakeTestDispatcher());
        // Server should hold reference to local_io_service
    });
}

// Test server construction doesn't block
TEST_F(ServerTest, ConstructorDoesNotBlock) {
    auto start = std::chrono::high_resolution_clock::now();
    
    server test_server(io_service, 8089, MakeTestDispatcher());
    
    auto end = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
    
    // Constructor should complete almost instantly (less than 100ms)
    EXPECT_LT(duration.count(), 100);
}

// Test server with minimum valid port (1024 for non-root)
TEST_F(ServerTest, MinimumNonPrivilegedPort) {
    ASSERT_NO_THROW({
        server test_server(io_service, 1024, MakeTestDispatcher());
    });
}

// Test server with maximum valid port
TEST_F(ServerTest, MaximumValidPort) {
    ASSERT_NO_THROW({
        server test_server(io_service, 65535, MakeTestDispatcher());
    });
}

//additional tests

// Test start_accept can be called manually
TEST_F(ServerTest, StartAcceptCanBeCalled) {
    TestableServer test_server(io_service, 8090, MakeTestDispatcher());
    ASSERT_NO_THROW({
        test_server.start_accept();
    });
}

// Test handle_accept normal flow (no error)
TEST_F(ServerTest, HandleAcceptNoError) {
    TestableServer test_server(io_service, 8091, MakeTestDispatcher());
    session* s = new session(io_service, MakeTestDispatcher());
    boost::system::error_code no_error; // default constructed is success
    ASSERT_NO_THROW({
        test_server.handle_accept(s, no_error);
    });
}

// Test handle_accept error flow (deletes session)
TEST_F(ServerTest, HandleAcceptWithError) {
    TestableServer test_server(io_service, 8092, MakeTestDispatcher());
    session* s = new session(io_service, MakeTestDispatcher());
    boost::system::error_code error = boost::asio::error::connection_aborted;
    // Should delete session without throwing
    ASSERT_NO_THROW({
        test_server.handle_accept(s, error);
    });
}

// Test multiple sequential accept calls
TEST_F(ServerTest, SequentialAcceptCalls) {
    TestableServer test_server(io_service, 8093, MakeTestDispatcher());
    ASSERT_NO_THROW({
        for (int i = 0; i < 5; ++i) {
            test_server.start_accept();
        }
    });
}

// Test server can handle io_service.run with async accepts (basic coverage)
TEST_F(ServerTest, AsyncAcceptSimulation) {
    TestableServer test_server(io_service, 8094, MakeTestDispatcher());

    // Run io_service briefly in a thread
    std::thread t([this]() {
        io_service.run_for(std::chrono::milliseconds(100));
    });
    t.join();

    SUCCEED(); // no crash means success
}

// Test multiple servers coexist and call start_accept
TEST_F(ServerTest, MultipleServersCallStartAccept) {
    TestableServer s1(io_service, 8095, MakeTestDispatcher());
    TestableServer s2(io_service, 8096, MakeTestDispatcher());

    ASSERT_NO_THROW({
        s1.start_accept();
        s2.start_accept();
    });
}
