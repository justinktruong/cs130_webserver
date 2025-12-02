#!/usr/bin/env bash
# Integration test for MarkdownHandler
# Exit on any error
set -e

# Determine build dir (cover both normal and coverage builds)
BUILD_DIR="build"
if [ -d "build_coverage" ]; then
    BUILD_DIR="build_coverage"
fi


SERVER="./${BUILD_DIR}/bin/webserver"
if [ ! -x "${SERVER}" ]; then
    echo "Error: ${SERVER} not found or not executable"
    exit 1
fi

# Create temporary directory for markdown files
TMP_MARKDOWN_ROOT=$(mktemp -d)

# --- Create Test Markdown Files ---

# 1. default file (read_me.md)
cat > "$TMP_MARKDOWN_ROOT/read_me.md" <<EOF
# Welcome to Docs!
This is the **default** file.

1. Item one
2. Item two
EOF

# 2. simple.md
cat > "$TMP_MARKDOWN_ROOT/simple.md" <<EOF
# Simple Page
This page has *simple* content.
Inline \`code\` works.
EOF

# 3. complex.md - Tests various features
cat > "$TMP_MARKDOWN_ROOT/complex.md" <<EOF
# Complex Document Title

This is a paragraph with a [link to Google](https://google.com).

## Sub-Section

A paragraph with **bold** and *italic* text.

### Code Block Test

\`\`\`
std::cout << "Hello" << std::endl;
\`\`\`

- Unordered list item
- Another item

1. Ordered item
2. Second ordered item

This is a **final** paragraph.
EOF

# 4. no_title.md
cat > "$TMP_MARKDOWN_ROOT/no_title.md" <<EOF
Just a file with no H1.
This should use the default title.
EOF

# 5. image.png - Non-markdown file to test 415
echo "Not a markdown file" > "$TMP_MARKDOWN_ROOT/image.png"

# 6. hidden.md - File with restricted permissions
cat > "$TMP_MARKDOWN_ROOT/hidden.md" <<EOF
Secret content.
EOF
# Note: chmod 000 is necessary, but the cleanup function handles restoring it.

# 7. no_extension - For extension inference test
cat > "$TMP_MARKDOWN_ROOT/no_extension.md" <<EOF
Content for no extension test.
EOF

# Restore permissions for hidden.md temporarily so chmod 000 works and cleanup works
chmod 755 "$TMP_MARKDOWN_ROOT/hidden.md"
chmod 000 "$TMP_MARKDOWN_ROOT/hidden.md" # Apply restricted permissions

# Create a temporary config file
TMP_CONFIG=$(mktemp)
cat > "$TMP_CONFIG" <<EOF
listen 8891;

location /markdown/ {
    handler MarkdownHandler;
    root $TMP_MARKDOWN_ROOT;
    default_file read_me.md;
}
EOF

echo "Wrote config to $TMP_CONFIG"
echo "Markdown root directory: $TMP_MARKDOWN_ROOT"

# Function to cleanup on exit
cleanup() {
    echo ""
    echo "Cleaning up..."
    # Restore permissions before attempting to remove
    chmod 755 "$TMP_MARKDOWN_ROOT/hidden.md" 2>/dev/null || true 
    kill $SERVER_PID 2>/dev/null || true
    rm -f "$TMP_CONFIG"
    rm -rf "$TMP_MARKDOWN_ROOT"
    echo "Cleanup complete"
}

# Set trap to ensure cleanup happens on exit (success or failure)
trap cleanup EXIT

# Start the server in the background using the temp config
"${SERVER}" "$TMP_CONFIG" &
SERVER_PID=$!

# Give the server a moment to start
sleep 2

echo ""
echo "==============================================="
echo "MarkdownHandler Integration Tests (Port 8891)"
echo "==============================================="
echo ""

# Track test results
TESTS_PASSED=0
TESTS_FAILED=0

# Helper function to run tests
# Args: test_name, expected_code, url, expected_content_fragment, expected_title_fragment
run_markdown_test() {
    local test_name="$1"
    local expected_code="$2"
    local url="$3"
    local expected_content="$4"
    local expected_title="$5" # Expected content in <title> tag
    
    echo -n "Testing $test_name... "
    
    # Use -w \n%{http_code} to put the code on the last line, and --path-as-is for traversal
    local curl_flags="-s -w \n%{http_code}" 
    if [[ "$url" == *..* ]]; then
        curl_flags="-s -w \n%{http_code} --path-as-is"
    fi
    
    # Capture raw response
    RESPONSE_RAW=$(curl $curl_flags "$url")
    
    # FIX 1: Robustly extract HTTP code by stripping all non-digit characters
    # Extract the last line (the status code)
    HTTP_CODE_RAW=$(echo "$RESPONSE_RAW" | tail -n1)
    # Strip non-digit characters (quotes, whitespace, newlines) to get a clean integer
    HTTP_CODE=$(echo "$HTTP_CODE_RAW" | tr -d '[:space:]"' | tr -d '\n')
    
    # Extract body (everything but the last line)
    BODY=$(echo "$RESPONSE_RAW" | sed '$d')
    
    # Comparison (Line 157 in your original error report)
    if [ "$HTTP_CODE" -eq "$expected_code" ]; then
        if [ "$expected_code" -ne 200 ]; then
            # For error cases, only check the HTTP code
            echo "PASSED (Code $expected_code)"
            TESTS_PASSED=$((TESTS_PASSED + 1))
            return
        fi

        # 200 OK case: Check content and title
        CONTENT_CHECK_PASSED=0
        TITLE_CHECK_PASSED=0

        # Check content fragment (using grep -F for fixed string searching)
        if echo "$BODY" | grep -qF "$expected_content"; then
            CONTENT_CHECK_PASSED=1
        fi

        # Check title fragment
        if echo "$BODY" | grep -qF "<title>$expected_title</title>"; then
            TITLE_CHECK_PASSED=1
        fi

        if [ $CONTENT_CHECK_PASSED -eq 1 ] && [ $TITLE_CHECK_PASSED -eq 1 ]; then
            echo "PASSED"
            TESTS_PASSED=$((TESTS_PASSED + 1))
        else
            echo "FAILED (Content or Title mismatch)"
            if [ $CONTENT_CHECK_PASSED -eq 0 ]; then
                echo "  Content check failed. Expected fragment: '$expected_content'"
            fi
            if [ $TITLE_CHECK_PASSED -eq 0 ]; then
                echo "  Title check failed. Expected title: '$expected_title'"
            fi
            TESTS_FAILED=$((TESTS_FAILED + 1))
        fi
    else
        echo "FAILED"
        echo "  Expected HTTP $expected_code, got HTTP $HTTP_CODE"
        echo "  Body: $BODY"
        TESTS_FAILED=$((TESTS_FAILED + 1))
    fi
}

echo "=== Successful Serving Tests ==="
echo ""

# Test 1: Access default file using base path (index file inference)
run_markdown_test "Access base path (default file)" 200 "http://localhost:8891/markdown/" "<h1>Welcome to Docs!</h1>" "Welcome to Docs!"

# Test 2: Access default file explicitly
# FIX 2: Simplified content check
run_markdown_test "Access default file explicitly" 200 "http://localhost:8891/markdown/read_me.md" "<strong>default</strong> file." "Welcome to Docs!"

# Test 3: Access markdown file without .md extension (extension inference)
# FIX 2: Simplified content check
run_markdown_test "Access file without extension" 200 "http://localhost:8891/markdown/simple" "This page has <em>simple</em> content." "Simple Page"

# Test 4: Access markdown file with .md extension
# FIX 2: Simplified content check
run_markdown_test "Access file with .md extension" 200 "http://localhost:8891/markdown/simple.md" "This page has <em>simple</em> content." "Simple Page"

# Test 5: Complex markdown rendering check (lists, code block, link)
run_markdown_test "Complex rendering (features check)" 200 "http://localhost:8891/markdown/complex" "<a href=\"https://google.com\">link to Google</a>" "Complex Document Title"

# Test 6: Title fallback (no H1)
run_markdown_test "Title fallback (no H1)" 200 "http://localhost:8891/markdown/no_title" "<p>Just a file with no H1.</p>" "Documentation"

# Test 7: Trailing slash on path
# FIX 2: Simplified content check
run_markdown_test "Trailing slash on specific path" 200 "http://localhost:8891/markdown/simple/" "This page has <em>simple</em> content." "Simple Page"

# Test 8: Path without extension that exists with extension
run_markdown_test "Path without extension" 200 "http://localhost:8891/markdown/no_extension" "Content for no extension test." "Documentation"

echo ""
echo "=== Error Handling Tests ==="
echo ""

# Test 9: 404 Not Found for non-existent file
run_markdown_test "404 Not Found" 404 "http://localhost:8891/markdown/nonexistent.md" "404 Not Found" "Documentation"

# Test 10: 415 Unsupported Media Type for non-.md file
run_markdown_test "415 Unsupported Media Type" 415 "http://localhost:8891/markdown/image.png" "415 Unsupported Media Type" "Documentation"

# Test 11: 400 Bad Request for directory traversal
# FIX: The curl helper function uses --path-as-is for this test.
run_markdown_test "400 Bad Request (Traversal)" 400 "http://localhost:8891/markdown/../read_me.md" "400 Bad Request" "Documentation"

# Test 12: 403 Forbidden for restricted file
run_markdown_test "403 Forbidden (Permissions)" 403 "http://localhost:8891/markdown/hidden.md" "403 Forbidden" "Documentation"

# Test 13: Query parameters stripped
# FIX 2: Simplified content check
run_markdown_test "Query parameters stripped" 200 "http://localhost:8891/markdown/simple.md?param=value&other=test" "This page has <em>simple</em> content." "Simple Page"

echo ""
echo "==============================================="
echo "MarkdownHandler Integration Test Results"
echo "==============================================="
echo "Tests Passed: $TESTS_PASSED"
echo "Tests Failed: $TESTS_FAILED"
echo ""

if [ $TESTS_FAILED -eq 0 ]; then
    echo "All MarkdownHandler integration tests passed!"
    exit 0
else
    echo "Some MarkdownHandler integration tests failed"
    exit 1
fi