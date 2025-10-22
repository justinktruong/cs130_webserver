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

TEST_F(NginxConfigParserFixture, SimpleStatement) {
    std::istringstream ss("listen 8080;");
    bool success = parser.Parse(&ss, &out_config);
    EXPECT_TRUE(success);
    ASSERT_EQ(out_config.statements_.size(), 1);
    EXPECT_EQ(out_config.statements_[0]->tokens_[0], "listen");
    EXPECT_EQ(out_config.statements_[0]->tokens_[1], "8080");
}

TEST_F(NginxConfigParserFixture, IgnoresComments) {
    std::istringstream ss("# this is a comment\nlisten 8080;");
    bool success = parser.Parse(&ss, &out_config);
    EXPECT_TRUE(success);
    ASSERT_EQ(out_config.statements_.size(), 1);
    EXPECT_EQ(out_config.statements_[0]->tokens_[0], "listen");
}

TEST_F(NginxConfigParserFixture, EmptyConfig) {
    std::istringstream ss("");
    bool success = parser.Parse(&ss, &out_config);
    EXPECT_TRUE(success);
    EXPECT_EQ(out_config.statements_.size(), 0);
}

TEST_F(NginxConfigParserFixture, NestedBlocks) {
    std::istringstream ss("server { listen 8080; location / { root /var/www; } }");
    bool success = parser.Parse(&ss, &out_config);
    EXPECT_TRUE(success);
    ASSERT_EQ(out_config.statements_.size(), 1);
    NginxConfig* child = out_config.statements_[0]->child_block_.get();
    ASSERT_NE(child, nullptr);
    EXPECT_EQ(child->statements_.size(), 2); // listen + location
}


TEST_F(NginxConfigParserFixture, EmptyBlock) {
    std::istringstream ss("server { }");
    bool success = parser.Parse(&ss, &out_config);
    EXPECT_TRUE(success);
    ASSERT_EQ(out_config.statements_.size(), 1);
    EXPECT_NE(out_config.statements_[0]->child_block_, nullptr);
    EXPECT_EQ(out_config.statements_[0]->child_block_->statements_.size(), 0);
}

//error cases
TEST_F(NginxConfigParserFixture, MissingSemicolon) {
    std::istringstream ss("listen 8080");
    bool success = parser.Parse(&ss, &out_config);
    EXPECT_FALSE(success);
}

TEST_F(NginxConfigParserFixture, BadSingleQuote) {
    std::istringstream ss("root '/var/www;");
    bool success = parser.Parse(&ss, &out_config);
    EXPECT_FALSE(success);
}

TEST_F(NginxConfigParserFixture, BadDoubleQuote) {
    std::istringstream ss("root \"/var/www;");
    bool success = parser.Parse(&ss, &out_config);
    EXPECT_FALSE(success);
}


// Port detection
TEST_F(NginxConfigParserFixture, GetPortTopLevel) {
    std::istringstream ss("listen 8080;");
    parser.Parse(&ss, &out_config);
    EXPECT_EQ(out_config.GetPort(), 8080);
}

TEST_F(NginxConfigParserFixture, GetPortNested) {
    std::istringstream ss("server { listen 9090; }");
    parser.Parse(&ss, &out_config);
    EXPECT_EQ(out_config.GetPort(), 9090);
}

TEST_F(NginxConfigParserFixture, NoPortReturnsMinusOne) {
    std::istringstream ss("server { root /var/www; }");
    parser.Parse(&ss, &out_config);
    EXPECT_EQ(out_config.GetPort(), -1);
}