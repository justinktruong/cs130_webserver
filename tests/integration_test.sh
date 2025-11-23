    #!/usr/bin/env bash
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

# Create a temporary config file
TMP_CONFIG=$(mktemp)
cat > "$TMP_CONFIG" <<'EOF'
listen 8888;

location / {
    handler DefaultHandler;
}

location /echo {
    handler EchoHandler;
}

EOF

echo "Wrote config to $TMP_CONFIG"

# Function to cleanup on exit
cleanup() {
    echo "Cleaning up..."
    kill $SERVER_PID 2>/dev/null || true
    rm "$TMP_CONFIG"
}

# Set trap to ensure cleanup happens on exit (success or failure)
trap cleanup EXIT

# Start the server in the background using the temp config
"${SERVER}" "$TMP_CONFIG" &
SERVER_PID=$!

# Give the server a moment to start
sleep 1

# Test #1: Test echo handler
echo "Running integration test on port 8888"
RESPONSE_ECHO=$(curl -s -o /dev/null -w "%{http_code}" http://localhost:8888/echo)

if [ "$RESPONSE_ECHO" -eq 200 ]; then
    echo "Basic GET request: PASSED"
else
    echo "Basic GET request: FAILED"
    echo "Response code: $RESPONSE_ECHO"
    exit 1
fi

# Test 2: Default handler returns 404
RESPONSE_DEFAULT=$(curl -s -o /dev/null -w "%{http_code}" http://localhost:8888/)
if [ "$RESPONSE_DEFAULT" -eq 404 ]; then
    echo "GET / (default handler): PASSED (404 Not Found)"
else
    echo "GET / (default handler): FAILED (expected 404, got $RESPONSE_DEFAULT)"
    exit 1
fi

# Used ChatGPT to help write this test
# Test 3: Malformed request returns 400 Bad Request
echo "Testing malformed request handling..."

# Uses nc to send an invalid header line 
RAW_RESPONSE=$(
    printf 'GET /echo HTTP/1.1\r\nHost: localhost\r\nBrokenHeaderWithoutColon\r\n\r\n' \
    | nc -q 1 localhost 8888 || true
)

STATUS_LINE=$(printf '%s\n' "$RAW_RESPONSE" | head -n 1)
STATUS_CODE=$(printf '%s\n' "$STATUS_LINE" | awk '{print $2}')

if [ "$STATUS_CODE" = "400" ]; then
    echo "Malformed request: PASSED (400 Bad Request)"
else
    echo "Malformed request: FAILED (expected 400, got '$STATUS_CODE')"
    exit 1
fi

echo "Integration test finished successfully"