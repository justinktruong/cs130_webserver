#include "gtest/gtest.h"
#include "request_parser.h"
#include <sstream>

class RequestParserFixture : public ::testing::Test {
  protected:
    HTTP_Request_Parser parser;
    HTTP_Request request;
};

// Tests if parse_request correctly parses and stores method, uri, and versions
TEST_F(RequestParserFixture, CorrectlyParse) {
  std::istringstream input("GET http://www.w3.org/pub/WWW/TheProject.html HTTP/1.1\r\n");
  bool success = parser.parse_request(&input, &request);

  EXPECT_TRUE("GET" == request.method &&
              "http://www.w3.org/pub/WWW/TheProject.html" == request.uri &&
              1 == request.version_major &&
              1 == request.version_minor);
}

// Should fail because method contains integers
TEST_F(RequestParserFixture, IntMethod) {
  std::istringstream input("123 http://www.w3.org/pub/WWW/TheProject.html HTTP/1.1 \r\n");
  bool success = parser.parse_request(&input, &request);

  EXPECT_FALSE(success);
}

// Should fail because method contains special characters
TEST_F(RequestParserFixture, SpecialCharacterMethod) {
  std::istringstream input("{\tGET} http://www.w3.org/pub/WWW/TheProject.html HTTP/1.1 \r\n");
  bool success = parser.parse_request(&input, &request);

  EXPECT_FALSE(success);
}

// Should fail because method is empty
TEST_F(RequestParserFixture, EmptyMethod) {
  std::istringstream input(" http://www.w3.org/pub/WWW/TheProject.html HTTP/1.1 \r\n");
  bool success = parser.parse_request(&input, &request);

  EXPECT_FALSE(success);
}

// Should fail because URI is empty
TEST_F(RequestParserFixture, EmptyURI) {
  std::istringstream input("POST HTTP/1.1 \r\n");
  bool success = parser.parse_request(&input, &request);

  EXPECT_FALSE(success);
}

// Should fail because URI contains cntrl characters
TEST_F(RequestParserFixture, CNTRL_URI) {
  std::istringstream input("POST \n\t\r HTTP/1.1 \r\n");
  bool success = parser.parse_request(&input, &request);

  EXPECT_FALSE(success);
}

// Should fail because version is not intgers
TEST_F(RequestParserFixture, NonIntVersion) {
  std::istringstream input("PUT http://www.w3.org/pub/WWW/TheProject.html HTTP/foo.bar \r\n");
  bool success = parser.parse_request(&input, &request);

  EXPECT_FALSE(success);
}

// Should fail because version does not start with H
TEST_F(RequestParserFixture, VersionMissingH) {
  std::istringstream input("DELETE http://www.w3.org/pub/WWW/TheProject.html TTP/1.1 \r\n");
  bool success = parser.parse_request(&input, &request);

  EXPECT_FALSE(success);
}

// Should fail because version missing T
TEST_F(RequestParserFixture, VersionMissingT) {
  std::istringstream input("GET http://www.w3.org/pub/WWW/TheProject.html HTP/1.1 \r\n");
  bool success = parser.parse_request(&input, &request);

  EXPECT_FALSE(success);
}

// Should fail because version missing P
TEST_F(RequestParserFixture, VersionMissingP) {
  std::istringstream input("GET http://www.w3.org/pub/WWW/TheProject.html HTT/1.1 \r\n");
  bool success = parser.parse_request(&input, &request);

  EXPECT_FALSE(success);
}

// Should fail because version missing /
TEST_F(RequestParserFixture, VersionMissingSlash) {
  std::istringstream input("GET http://www.w3.org/pub/WWW/TheProject.html HTTP1.1 \r\n");
  bool success = parser.parse_request(&input, &request);

  EXPECT_FALSE(success);
}

// Should fail because version missing major
TEST_F(RequestParserFixture, VersionMissingMajor) {
  std::istringstream input("GET http://www.w3.org/pub/WWW/TheProject.html HTTP/ \r\n");
  bool success = parser.parse_request(&input, &request);

  EXPECT_FALSE(success);
}

// Should fail because version missing minor
TEST_F(RequestParserFixture, VersionMissingMinor) {
  std::istringstream input("GET http://www.w3.org/pub/WWW/TheProject.html HTTP/1. \r\n");
  bool success = parser.parse_request(&input, &request);

  EXPECT_FALSE(success);
}
