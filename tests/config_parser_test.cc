#include "gtest/gtest.h"
#include "config_parser.h"

class NginxConfigParserFixture : public ::testing::Test {
  /* Text fixture provides a parser and an output config object
  so each test can does not need to redefine them */
  protected:
    NginxConfigParser parser;
    NginxConfig out_config;
};

TEST(NginxConfigParserTest, SimpleConfig) {
  NginxConfigParser parser;
  NginxConfig out_config;

  bool success = parser.Parse("example_configs/simple", &out_config);

  EXPECT_TRUE(success);
}

// Succeed if parser is able to parse simple config file
TEST_F(NginxConfigParserFixture, SimpleConfigFixture) {
  bool success = parser.Parse("example_configs/simple", &out_config);

  EXPECT_TRUE(success);
}

// Succeed if parser is able to ignore comments
TEST_F(NginxConfigParserFixture, Comments) {
  bool success = parser.Parse("example_configs/comment", &out_config);

  EXPECT_TRUE(success);
}

// Succeed if parser fails to parse strings are missing a single quotation
TEST_F(NginxConfigParserFixture, MissingEndQuotation) {
  bool success = parser.Parse("example_configs/missing_quote", &out_config);

  EXPECT_FALSE(success);
}

// Succeed if parser fails to parse statements that don't start normally
TEST_F(NginxConfigParserFixture, NotNormalToStartToken) {
  bool success = parser.Parse("example_configs/not_normal_start", &out_config);

  EXPECT_FALSE(success);
}

// Succeed if parser fails to parse statements missing semicolons
TEST_F(NginxConfigParserFixture, MissingLastSemicolon) {
  bool success = parser.Parse("example_configs/missing_semicolon", &out_config);

  EXPECT_FALSE(success);
}

// Succeed if parser is able to parse an empty config file
TEST_F(NginxConfigParserFixture, Empty) {
  bool success = parser.Parse("example_configs/empty", &out_config);

  EXPECT_TRUE(success);
}

// Succeed if parser is able to parse multiple statements
TEST_F(NginxConfigParserFixture, MultipleStatements) {
  bool success = parser.Parse("example_configs/multiple_statements", &out_config);

  EXPECT_TRUE(success);
}

// Succeed if parser is able to parse empty brackets
TEST_F(NginxConfigParserFixture, EmptyBrackets) {
  bool success = parser.Parse("example_configs/empty_brackets", &out_config);

  EXPECT_TRUE(success);
}

// Succeed if parser fails to parse single-quoted strings without whitespace
TEST_F(NginxConfigParserFixture, SingleQuoteWhitespacce) {
  bool success = parser.Parse("example_configs/single_quote_whitespace", &out_config);

  EXPECT_FALSE(success);
}

// Succeed if parser fails to parse double-quoted strings without whitespace
TEST_F(NginxConfigParserFixture, DoubleQuoteWhitespacce) {
  bool success = parser.Parse("example_configs/double_quote_whitespace", &out_config);

  EXPECT_FALSE(success);
}

// Succeed if parser is able to parse nested brackets
TEST_F(NginxConfigParserFixture, NestedBrackets) {
  bool success = parser.Parse("example_configs/nested_brackets", &out_config);

  EXPECT_TRUE(success);
}

// Succeed if parser is able to parse backslash escaping within quoted strings
TEST_F(NginxConfigParserFixture, BackslashEscaping) {
  bool success = parser.Parse("example_configs/backslash_escaping", &out_config);

  EXPECT_TRUE(success);
}

// Succeeds if parser is able to find port by itself
TEST_F(NginxConfigParserFixture, GettingUnnestedPort) {
  bool success = parser.Parse("example_configs/port_only", &out_config);
  EXPECT_TRUE(success);

  int port = out_config.GetPort();
  EXPECT_EQ(port, 8080);
}

// Succeeds if parser is able to find port in child block
TEST_F(NginxConfigParserFixture, GettingNesttedPort) {
  bool success = parser.Parse("example_configs/nested_port", &out_config);
  EXPECT_TRUE(success);

  int port = out_config.GetPort();
  EXPECT_EQ(port, 8080);
}


// Succeeds if parser returns error when theres no port
TEST_F(NginxConfigParserFixture, NoPort) {
  bool success = parser.Parse("example_configs/empty", &out_config);
  EXPECT_TRUE(success);

  int port = out_config.GetPort();
  EXPECT_EQ(port, -1);
}