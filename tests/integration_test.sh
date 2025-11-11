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

echo "Integration test finished successfully"