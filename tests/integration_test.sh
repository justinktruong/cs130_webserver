#!/usr/bin/env bash
set -e

# Use a fixed port for testing
PORT=8000

# Create a temporary config file
TMP_CONFIG=$(mktemp)
echo "port $PORT;" > "$TMP_CONFIG"

# Function to clean up the server and temp file
cleanup() {
    if [ ! -z "$SERVER_PID" ]; then
        echo "Killing server process $SERVER_PID"
        kill $SERVER_PID 2>/dev/null || true
        wait $SERVER_PID 2>/dev/null || true
    fi
    rm -f "$TMP_CONFIG"
}

# Ensure cleanup runs on EXIT, even if the script fails
trap cleanup EXIT

# Start the server in the background
./build/bin/webserver "$TMP_CONFIG" &
SERVER_PID=$!

# Give the server a moment to start
sleep 2

# Run the integration test
echo "Running integration test on port $PORT"

RESPONSE=$(curl -s -o /dev/null -w "%{http_code}" http://localhost:$PORT/)
if [ "$RESPONSE" -eq 200 ]; then
    echo "Basic GET request: PASSED"
else
    echo "Basic GET request: FAILED"
    echo "Response code: $RESPONSE"
    exit 1
fi

echo "Integration test finished successfully"
