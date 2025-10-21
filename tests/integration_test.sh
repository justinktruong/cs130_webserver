#!/usr/bin/env bash

# Exit on any error
set -e

# Create a temporary config file
TMP_CONFIG=$(mktemp)
echo "port 8888;" > "$TMP_CONFIG"

# Start the server in the background using the temp config
./build/bin/webserver "$TMP_CONFIG" &
SERVER_PID=$!

# Give the server a moment to start
sleep 1

# Test if the server is running and responding
echo "Running integration test on port 8888"

RESPONSE=$(curl -s -o /dev/null -w "%{http_code}" http://localhost:8888/)
if [ "$RESPONSE" -eq 200 ]; then
    echo "Basic GET request: PASSED"
else
    echo "Basic GET request: FAILED"
    echo "Response code: $RESPONSE"
    kill $SERVER_PID || true
    rm "$TMP_CONFIG"
    exit 1
fi

# Kill the server and clean up
kill $SERVER_PID || true
rm "$TMP_CONFIG"

echo "Integration test finished successfully"
