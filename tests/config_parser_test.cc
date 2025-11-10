#include "gtest/gtest.h"
#include "config_parser.h"

using HandlerConfiguration = std::map<std::string, std::string>;
using RoutingTable = std::map<std::string, HandlerConfiguration>;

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

// Test ToString methods
TEST_F(NginxConfigParserFixture, ToStringSimpleStatement) {
    std::istringstream ss("listen 8080;");
    parser.Parse(&ss, &out_config);
    std::string result = out_config.ToString(0);
    EXPECT_NE(result.find("listen"), std::string::npos);
    EXPECT_NE(result.find("8080"), std::string::npos);
}

TEST_F(NginxConfigParserFixture, ToStringNestedBlock) {
    std::istringstream ss("server { listen 8080; }");
    parser.Parse(&ss, &out_config);
    std::string result = out_config.ToString(0);
    EXPECT_NE(result.find("server"), std::string::npos);
    EXPECT_NE(result.find("{"), std::string::npos);
    EXPECT_NE(result.find("}"), std::string::npos);
}

TEST_F(NginxConfigParserFixture, ToStringWithDepth) {
    std::istringstream ss("server { listen 8080; }");
    parser.Parse(&ss, &out_config);
    std::string result = out_config.ToString(2);
    EXPECT_TRUE(result.length() > 0);
}

TEST_F(NginxConfigParserFixture, ToStringMultipleStatements) {
    std::istringstream ss("listen 8080; root /var/www;");
    parser.Parse(&ss, &out_config);
    std::string result = out_config.ToString(0);
    EXPECT_NE(result.find("listen"), std::string::npos);
    EXPECT_NE(result.find("root"), std::string::npos);
}

// Test error conditions
TEST_F(NginxConfigParserFixture, BlockWithoutSemicolon) {
    std::istringstream ss("server { listen 8080 }");
    bool success = parser.Parse(&ss, &out_config);
    EXPECT_FALSE(success);
}

TEST_F(NginxConfigParserFixture, SemicolonAfterBlock) {
    std::istringstream ss("server { };");
    bool success = parser.Parse(&ss, &out_config);
    EXPECT_FALSE(success);
}

// Test port detection with various formats
// Removed test as updated API uses listen keyword only
// TEST_F(NginxConfigParserFixture, PortKeyword) {
//     std::istringstream ss("port 8080;");
//     parser.Parse(&ss, &out_config);
//     EXPECT_EQ(out_config.GetPort(), 8080);
// }

TEST_F(NginxConfigParserFixture, ListenKeyword) {
    std::istringstream ss("listen 8080;");
    parser.Parse(&ss, &out_config);
    EXPECT_EQ(out_config.GetPort(), 8080);
}

TEST_F(NginxConfigParserFixture, InvalidPortNumber) {
    std::istringstream ss("listen abc;");
    parser.Parse(&ss, &out_config);
    EXPECT_EQ(out_config.GetPort(), -1);
}

TEST_F(NginxConfigParserFixture, PortInMultipleBlocks) {
    std::istringstream ss("server { listen 8080; } server { listen 9090; }");
    parser.Parse(&ss, &out_config);
    int port = out_config.GetPort();
    EXPECT_TRUE(port == 8080 || port == 9090);
}

TEST_F(NginxConfigParserFixture, DeeplyNestedPort) {
    std::istringstream ss("http { server { location / { listen 8080; } } }");
    parser.Parse(&ss, &out_config);
    EXPECT_EQ(out_config.GetPort(), 8080);
}

// Test multiple tokens in a statement
TEST_F(NginxConfigParserFixture, MultipleTokens) {
    std::istringstream ss("root /var/www/html;");
    parser.Parse(&ss, &out_config);
    ASSERT_EQ(out_config.statements_.size(), 1);
    EXPECT_EQ(out_config.statements_[0]->tokens_.size(), 2);
}

TEST_F(NginxConfigParserFixture, ThreeTokenStatement) {
    std::istringstream ss("proxy_pass http://backend;");
    parser.Parse(&ss, &out_config);
    ASSERT_EQ(out_config.statements_.size(), 1);
    EXPECT_EQ(out_config.statements_[0]->tokens_.size(), 2);
}

// Test file parsing error (non-existent file)
TEST_F(NginxConfigParserFixture, NonExistentFile) {
    bool success = parser.Parse("nonexistent_file.conf", &out_config);
    EXPECT_FALSE(success);
}

// Test whitespace variations
TEST_F(NginxConfigParserFixture, TabsAndSpaces) {
    std::istringstream ss("\t  listen\t\t8080  ;  ");
    bool success = parser.Parse(&ss, &out_config);
    EXPECT_TRUE(success);
}

TEST_F(NginxConfigParserFixture, NewlinesInConfig) {
    std::istringstream ss("listen\n8080\n;");
    bool success = parser.Parse(&ss, &out_config);
    EXPECT_TRUE(success);
}

// Edge cases
TEST_F(NginxConfigParserFixture, OnlyWhitespace) {
    std::istringstream ss("   \t\n   ");
    bool success = parser.Parse(&ss, &out_config);
    EXPECT_TRUE(success);
    EXPECT_EQ(out_config.statements_.size(), 0);
}

TEST_F(NginxConfigParserFixture, OnlyComments) {
    std::istringstream ss("# comment 1\n# comment 2\n");
    bool success = parser.Parse(&ss, &out_config);
    EXPECT_TRUE(success);
    EXPECT_EQ(out_config.statements_.size(), 0);
}

// Test statement with only port keyword
TEST_F(NginxConfigParserFixture, PortOnlyOneToken) {
    std::istringstream ss("listen;");
    parser.Parse(&ss, &out_config);
    EXPECT_EQ(out_config.GetPort(), -1);
}

// Test deeply nested empty blocks
TEST_F(NginxConfigParserFixture, DeeplyNestedEmptyBlocks) {
    std::istringstream ss("a { b { c { } } }");
    bool success = parser.Parse(&ss, &out_config);
    EXPECT_TRUE(success);
}

// Test carriage return handling
TEST_F(NginxConfigParserFixture, CarriageReturnInConfig) {
    std::istringstream ss("listen 8080;\r\nserver { }\r\n");
    bool success = parser.Parse(&ss, &out_config);
    EXPECT_TRUE(success);
}

// Test tokens with special characters
TEST_F(NginxConfigParserFixture, TokensWithHyphen) {
    std::istringstream ss("user-agent test;");
    bool success = parser.Parse(&ss, &out_config);
    EXPECT_TRUE(success);
}

TEST_F(NginxConfigParserFixture, TokensWithUnderscore) {
    std::istringstream ss("max_body_size 1024;");
    bool success = parser.Parse(&ss, &out_config);
    EXPECT_TRUE(success);
}

// Test comment at end of file without newline
TEST_F(NginxConfigParserFixture, CommentAtEOF) {
    std::istringstream ss("listen 8080; # comment");
    bool success = parser.Parse(&ss, &out_config);
    EXPECT_TRUE(success);
}

// Test multiple statements on one line
TEST_F(NginxConfigParserFixture, MultipleStatementsOneLine) {
    std::istringstream ss("listen 8080; root /var/www;");
    bool success = parser.Parse(&ss, &out_config);
    EXPECT_TRUE(success);
    EXPECT_EQ(out_config.statements_.size(), 2);
}

// Test nested blocks with multiple levels
TEST_F(NginxConfigParserFixture, TripleNestedBlocks) {
    std::istringstream ss("http { server { location / { root /www; } } }");
    bool success = parser.Parse(&ss, &out_config);
    EXPECT_TRUE(success);
}

// Test GetPort with no statements
TEST_F(NginxConfigParserFixture, GetPortEmptyConfig) {
    EXPECT_EQ(out_config.GetPort(), -1);
}

// Test parsing with quoted semicolons
TEST_F(NginxConfigParserFixture, QuotedSemicolon) {
    std::istringstream ss("text 'value;more' extra;");
    bool success = parser.Parse(&ss, &out_config);
    EXPECT_TRUE(success);
}

// Test block followed by statement
TEST_F(NginxConfigParserFixture, BlockFollowedByStatement) {
    std::istringstream ss("server { } listen 8080;");
    bool success = parser.Parse(&ss, &out_config);
    EXPECT_TRUE(success);
    EXPECT_EQ(out_config.statements_.size(), 2);
}

// Test statement followed by block
TEST_F(NginxConfigParserFixture, StatementFollowedByBlock) {
    std::istringstream ss("listen 8080; server { }");
    bool success = parser.Parse(&ss, &out_config);
    EXPECT_TRUE(success);
    EXPECT_EQ(out_config.statements_.size(), 2);
}

// Test multiple nested blocks at same level
TEST_F(NginxConfigParserFixture, MultipleNestedBlocksSameLevel) {
    std::istringstream ss("server { location /a { } location /b { } }");
    bool success = parser.Parse(&ss, &out_config);
    EXPECT_TRUE(success);
}

// Test empty block with statement after
TEST_F(NginxConfigParserFixture, EmptyBlockWithStatementAfter) {
    std::istringstream ss("server { } listen 8080;");
    bool success = parser.Parse(&ss, &out_config);
    EXPECT_TRUE(success);
}

// Test ToString with nested and depth
TEST_F(NginxConfigParserFixture, ToStringDeeplyNested) {
    std::istringstream ss("a { b { c { d e; } } }");
    parser.Parse(&ss, &out_config);
    std::string result = out_config.ToString(0);
    EXPECT_NE(result.find("a"), std::string::npos);
    EXPECT_NE(result.find("d"), std::string::npos);
}

// Test port in first of multiple blocks
TEST_F(NginxConfigParserFixture, PortInFirstBlock) {
    std::istringstream ss("server { listen 7777; } server { root /www; }");
    parser.Parse(&ss, &out_config);
    EXPECT_EQ(out_config.GetPort(), 7777);
}

// Test port in second of multiple blocks
TEST_F(NginxConfigParserFixture, PortInSecondBlock) {
    std::istringstream ss("server { root /www; } server { listen 7777; }");
    parser.Parse(&ss, &out_config);
    EXPECT_EQ(out_config.GetPort(), 7777);
}

// Test config with only a block
TEST_F(NginxConfigParserFixture, OnlyBlock) {
    std::istringstream ss("server { }");
    bool success = parser.Parse(&ss, &out_config);
    EXPECT_TRUE(success);
    EXPECT_EQ(out_config.statements_.size(), 1);
}

// Test config with only a statement
TEST_F(NginxConfigParserFixture, OnlyStatement) {
    std::istringstream ss("listen 8080;");
    bool success = parser.Parse(&ss, &out_config);
    EXPECT_TRUE(success);
    EXPECT_EQ(out_config.statements_.size(), 1);
}

// Test block with single statement
TEST_F(NginxConfigParserFixture, BlockWithSingleStatement) {
    std::istringstream ss("server { listen 8080; }");
    bool success = parser.Parse(&ss, &out_config);
    EXPECT_TRUE(success);
    ASSERT_EQ(out_config.statements_.size(), 1);
    EXPECT_NE(out_config.statements_[0]->child_block_, nullptr);
}

// Test consecutive blocks
TEST_F(NginxConfigParserFixture, ConsecutiveBlocks) {
    std::istringstream ss("server { } location { } http { }");
    bool success = parser.Parse(&ss, &out_config);
    EXPECT_TRUE(success);
    EXPECT_EQ(out_config.statements_.size(), 3);
}

// Test long token
TEST_F(NginxConfigParserFixture, LongToken) {
    std::string long_token(1000, 'a');
    std::istringstream ss(long_token + ";");
    bool success = parser.Parse(&ss, &out_config);
    EXPECT_TRUE(success);
}

// Test many statements
TEST_F(NginxConfigParserFixture, ManyStatements) {
    std::ostringstream config;
    for (int i = 0; i < 100; i++) {
        config << "statement" << i << " value;";
    }
    std::istringstream ss(config.str());
    bool success = parser.Parse(&ss, &out_config);
    EXPECT_TRUE(success);
    EXPECT_EQ(out_config.statements_.size(), 100);
}

// Test backslash escaping in single quotes
TEST_F(NginxConfigParserFixture, BackslashInSingleQuotes) {
    std::istringstream ss("text 'path\\\\file' ;");
    bool success = parser.Parse(&ss, &out_config);
    EXPECT_TRUE(success);
}

// Test backslash escaping in double quotes
TEST_F(NginxConfigParserFixture, BackslashInDoubleQuotes) {
    std::istringstream ss("text \"path\\\\file\" ;");
    bool success = parser.Parse(&ss, &out_config);
    EXPECT_TRUE(success);
}


// Tests for building Dispatch routing table
// Testing if routing table is built correct
TEST_F(NginxConfigParserFixture, CorrectRoutingTable) {
    bool success = parser.Parse("example_configs/server_config", &out_config);
    EXPECT_TRUE(success);

    RoutingTable routing_table = out_config.buildRoutingTable();
    RoutingTable epected_table = {
        {"/echo", {{"handler", "EchoHandler"}}},
        { "/static", {{"handler", "StaticHandler"},
                        {"root", "../files/"}}},
        { "/static1", {{"handler", "StaticHandler"},
                        {"root", "../files1/"}}}};
    EXPECT_EQ(routing_table, epected_table);
}

// Testing if routing table is built correct when config file has trailing '/'
TEST_F(NginxConfigParserFixture, TrailingRoutingTable) {
    bool success = parser.Parse("example_configs/trailing_server_config", &out_config);
    EXPECT_TRUE(success);

    RoutingTable routing_table = out_config.buildRoutingTable();
    RoutingTable epected_table = {{"/echo", {{"handler", "EchoHandler"}}}};
    EXPECT_EQ(routing_table, epected_table);
}

// Testing if routing table is adds slash to location if missing
TEST_F(NginxConfigParserFixture, AddsSlash) {
    bool success = parser.Parse("example_configs/adds_slash", &out_config);
    EXPECT_TRUE(success);

    RoutingTable routing_table = out_config.buildRoutingTable();
    RoutingTable epected_table = {{"/echo", {{"handler", "EchoHandler"}}}};
    EXPECT_EQ(routing_table, epected_table);
}

// Tests if it throws an error when there are no configuration block for url location
TEST_F(NginxConfigParserFixture, NoLocationConfig) {
    bool success = parser.Parse("example_configs/no_location_config", &out_config);
    EXPECT_TRUE(success);

    EXPECT_THROW(out_config.buildRoutingTable(), std::runtime_error);
}

// Tests if it throws an error when there are duplicate url location in config
TEST_F(NginxConfigParserFixture, DuplicateLocation) {
    bool success = parser.Parse("example_configs/duplicate_server_config", &out_config);
    EXPECT_TRUE(success);

    EXPECT_THROW(out_config.buildRoutingTable(), std::runtime_error);
}

// Tests if it throws an error when there are no handler specified for a url
TEST_F(NginxConfigParserFixture, NoHandler) {
    bool success = parser.Parse("example_configs/no_handler", &out_config);
    EXPECT_TRUE(success);

    EXPECT_THROW(out_config.buildRoutingTable(), std::runtime_error);
}

// Tests if it throws an error when there are url location is empty
TEST_F(NginxConfigParserFixture, EmptyLocation) {
    bool success = parser.Parse("example_configs/empty_location", &out_config);
    EXPECT_TRUE(success);

    EXPECT_THROW(out_config.buildRoutingTable(), std::runtime_error);
}

// Tests if it throws an error when configuration includes more than 3 token
TEST_F(NginxConfigParserFixture, ThreeTokenLocation) {
    bool success = parser.Parse("example_configs/three_token_location", &out_config);
    EXPECT_TRUE(success);

    EXPECT_THROW(out_config.buildRoutingTable(), std::runtime_error);
}
