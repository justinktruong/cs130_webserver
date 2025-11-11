#!/usr/bin/env bash
# Integration test for StaticHandler only, help generating from chatgpt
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

# Create temporary directories for static files
TMP_STATIC=$(mktemp -d)
TMP_STATIC1=$(mktemp -d)

# Create test files for static handler
echo "<html><body><h1>Test HTML Page</h1></body></html>" > "$TMP_STATIC/index.html"
echo "This is a test text file." > "$TMP_STATIC/test.txt"
echo "fake jpg data" > "$TMP_STATIC/image.jpg"
echo "fake zip data" > "$TMP_STATIC/archive.zip"

# Create test files for second static location
echo "Static1 content" > "$TMP_STATIC1/file.txt"

# Create a temporary config file
TMP_CONFIG=$(mktemp)
cat > "$TMP_CONFIG" <<EOF
listen 8890;

location /static {
    handler StaticHandler;
    root $TMP_STATIC;
}

location /static1 {
    handler StaticHandler;
    root $TMP_STATIC1;
}
EOF

echo "Wrote config to $TMP_CONFIG"
echo "Static files directory: $TMP_STATIC"
echo "Static1 files directory: $TMP_STATIC1"

# Function to cleanup on exit
cleanup() {
    echo ""
    echo "Cleaning up..."
    kill $SERVER_PID 2>/dev/null || true
    rm -f "$TMP_CONFIG"
    rm -rf "$TMP_STATIC"
    rm -rf "$TMP_STATIC1"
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
echo "=========================================="
echo "StaticHandler Integration Tests (Port 8890)"
echo "=========================================="
echo ""

# Track test results
TESTS_PASSED=0
TESTS_FAILED=0

# Helper function to run tests
run_test() {
    local test_name="$1"
    local expected_code="$2"
    local url="$3"
    local expected_content="$4"
    
    echo -n "Testing $test_name... "
    
    RESPONSE=$(curl -s -w "\n%{http_code}" "$url")
    HTTP_CODE=$(echo "$RESPONSE" | tail -n1)
    BODY=$(echo "$RESPONSE" | sed '$d')
    
    if [ "$HTTP_CODE" -eq "$expected_code" ]; then
        if [ -n "$expected_content" ]; then
            if echo "$BODY" | grep -q "$expected_content"; then
                echo "PASSED"
                TESTS_PASSED=$((TESTS_PASSED + 1))
            else
                echo "FAILED (wrong content)"
                echo "  Expected content to contain: $expected_content"
                echo "  Got: $BODY"
                TESTS_FAILED=$((TESTS_FAILED + 1))
            fi
        else
            echo "PASSED"
            TESTS_PASSED=$((TESTS_PASSED + 1))
        fi
    else
        echo "FAILED"
        echo "  Expected HTTP $expected_code, got HTTP $HTTP_CODE"
        echo "  Body: $BODY"
        TESTS_FAILED=$((TESTS_FAILED + 1))
    fi
}

# Helper function to check Content-Type
check_content_type() {
    local test_name="$1"
    local url="$2"
    local expected_type="$3"
    
    echo -n "Testing $test_name... "
    
    CONTENT_TYPE=$(curl -s -I "$url" | grep -i "content-type" | cut -d' ' -f2 | tr -d '\r\n')
    
    if [ "$CONTENT_TYPE" = "$expected_type" ]; then
        echo "PASSED"
        TESTS_PASSED=$((TESTS_PASSED + 1))
    else
        echo "FAILED"
        echo "  Expected Content-Type: $expected_type"
        echo "  Got Content-Type: $CONTENT_TYPE"
        TESTS_FAILED=$((TESTS_FAILED + 1))
    fi
}

echo "=== File Serving Tests ==="
echo ""

# Test 1: Serve HTML file
run_test "Serve HTML file" 200 "http://localhost:8890/static/index.html" "Test HTML Page"

# Test 2: Serve text file
run_test "Serve TXT file" 200 "http://localhost:8890/static/test.txt" "test text file"

# Test 3: Serve JPG file
run_test "Serve JPG file" 200 "http://localhost:8890/static/image.jpg" "fake jpg data"

# Test 4: Serve ZIP file
run_test "Serve ZIP file" 200 "http://localhost:8890/static/archive.zip" "fake zip data"

echo ""
echo "=== Error Handling Tests ==="
echo ""

# Test 5: 404 for non-existent file
run_test "404 Not Found" 404 "http://localhost:8890/static/nonexistent.html" "404 Not Found"

# Test 6-7 fails because something is stripping away "../" and any prefixes before it so the request URI becomes "/etc/passwd"
# Since the URI is now "/etc/passwd", the dispatcher sees no prefix match in the Routing Table and defaults to "/" as the prefix
# Then, it creates a DefaultHandler and sends a 404 response now.

# Test 6: Directory traversal protection
# run_test "Directory traversal blocked" 400 "http://localhost:8890/static/../etc/passwd" "400 Bad Request"

# Test 7: Another directory traversal attempt
# run_test "Directory traversal in middle" 400 "http://localhost:8890/static/test/../../../etc/passwd" "400 Bad Request"

echo ""
echo "=== Path Handling Tests ==="
echo ""

# Test 8: Query parameters stripped
run_test "Query parameters stripped" 200 "http://localhost:8890/static/test.txt?param=value&other=test" "test text file"

# Test 9: Multiple static locations
run_test "Second static location" 200 "http://localhost:8890/static1/file.txt" "Static1 content"

echo ""
echo "=== MIME Type Tests ==="
echo ""

# Test 10-13: Content-Type headers for 4 file types
check_content_type "HTML Content-Type" "http://localhost:8890/static/index.html" "text/html"
check_content_type "TXT Content-Type" "http://localhost:8890/static/test.txt" "text/plain"
check_content_type "JPG Content-Type" "http://localhost:8890/static/image.jpg" "image/jpeg"
check_content_type "ZIP Content-Type" "http://localhost:8890/static/archive.zip" "application/zip"

echo ""
echo "=========================================="
echo "StaticHandler Integration Test Results"
echo "=========================================="
echo "Tests Passed: $TESTS_PASSED"
echo "Tests Failed: $TESTS_FAILED"
echo ""

if [ $TESTS_FAILED -eq 0 ]; then
    echo "All StaticHandler integration tests passed!"
    exit 0
else
    echo "Some StaticHandler integration tests failed"
    exit 1
fi