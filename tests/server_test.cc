#include <gtest/gtest.h>
#include "server.h"
#include <boost/asio.hpp>
#include <thread>
#include <chrono>

class ServerTest : public ::testing::Test {
protected:
    boost::asio::io_service io_service;
};

// Test server construction with valid port
TEST_F(ServerTest, ServerCreationValidPort) {
    ASSERT_NO_THROW({
        server test_server(io_service, 8080);
    });
}

// Test server construction with different common ports
TEST_F(ServerTest, ServerCreationDifferentPorts) {
    ASSERT_NO_THROW({
        server test_server1(io_service, 8081);
    });
    
    ASSERT_NO_THROW({
        server test_server2(io_service, 8082);
    });
}

// Test server construction with high port numbers
TEST_F(ServerTest, ServerCreationHighPort) {
    ASSERT_NO_THROW({
        server test_server(io_service, 65000);
    });
}

// Test that server can be destroyed properly
TEST_F(ServerTest, ServerDestruction) {
    server* test_server = new server(io_service, 8083);
    ASSERT_NO_THROW(delete test_server);
}

// Test server with port 0 (OS assigns available port)
TEST_F(ServerTest, ServerWithOSAssignedPort) {
    ASSERT_NO_THROW({
        server test_server(io_service, 0);
    });
}

// Test multiple servers can coexist on different ports
TEST_F(ServerTest, MultipleServersOnDifferentPorts) {
    ASSERT_NO_THROW({
        server test_server1(io_service, 8084);
        server test_server2(io_service, 8085);
        // Both should coexist without issues
    });
}

// Test that creating server on same port twice fails appropriately
TEST_F(ServerTest, CannotBindSamePortTwice) {
    server test_server1(io_service, 8086);
    
    // Attempting to bind to the same port should throw
    EXPECT_THROW({
        server test_server2(io_service, 8086);
    }, boost::system::system_error);
}

// Test server with io_service that can be run briefly
TEST_F(ServerTest, ServerWithRunningIOService) {
    server test_server(io_service, 8087);
    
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
        server test_server(local_io_service, 8088);
        // Server should hold reference to local_io_service
    });
}

// Test server construction doesn't block
TEST_F(ServerTest, ConstructorDoesNotBlock) {
    auto start = std::chrono::high_resolution_clock::now();
    
    server test_server(io_service, 8089);
    
    auto end = std::chrono::high_resolution_clock::now();
    auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
    
    // Constructor should complete almost instantly (less than 100ms)
    EXPECT_LT(duration.count(), 100);
}

// Test server with minimum valid port (1024 for non-root)
TEST_F(ServerTest, MinimumNonPrivilegedPort) {
    ASSERT_NO_THROW({
        server test_server(io_service, 1024);
    });
}

// Test server with maximum valid port
TEST_F(ServerTest, MaximumValidPort) {
    ASSERT_NO_THROW({
        server test_server(io_service, 65535);
    });
}