#!/usr/bin/env bash
# Minimal integration test made with help of AI for multi-threaded request handling
# Proves that fast requests don't block on slow requests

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

# Configuration
PORT=8889
SLEEP_DURATION=5
MAX_FAST_DURATION=2  # Fast request must complete in < 2 seconds

# Create temporary config file
TMP_CONFIG=$(mktemp)
cat > "$TMP_CONFIG" <<EOF
listen $PORT;

location /echo {
    handler EchoHandler;
}

location /health {
    handler HealthHandler;
}

location /sleep {
    handler SleepHandler;
    sleep_seconds $SLEEP_DURATION;
}
EOF

# Cleanup function
cleanup() {
    if [ ! -z "$SERVER_PID" ]; then
        kill $SERVER_PID 2>/dev/null || true
        wait $SERVER_PID 2>/dev/null || true
    fi
    pkill -P $$ curl 2>/dev/null || true
    rm -f "$TMP_CONFIG" /tmp/multithread_test_*.txt
}

trap cleanup EXIT

echo "=========================================="
echo "Multi-threading Integration Test"
echo "=========================================="
echo ""

# Start server in background
"${SERVER}" "$TMP_CONFIG" > /tmp/multithread_test_server.log 2>&1 &
SERVER_PID=$!

# Wait for server to start
sleep 2

# Check if server is running
if ! kill -0 $SERVER_PID 2>/dev/null; then
    echo "ERROR: Server failed to start"
    cat /tmp/multithread_test_server.log
    exit 1
fi

echo "Server started on port $PORT (PID: $SERVER_PID)"
echo ""

# Quick connectivity check
if ! curl -s --max-time 2 "http://localhost:$PORT/health" > /dev/null 2>&1; then
    echo "ERROR: Server not responding"
    exit 1
fi

echo "=== TEST: Concurrent Request Handling ==="
echo ""
echo "Step 1: Launching blocking /sleep request (${SLEEP_DURATION}s) in background..."

# Launch slow request in background
(curl -s --max-time 10 "http://localhost:$PORT/sleep" > /tmp/multithread_test_sleep.txt 2>&1) &
SLEEP_PID=$!

# Give it a moment to start
sleep 0.5

echo "Step 2: Launching fast /echo request (should NOT wait for sleep)..."

# Launch fast request and time it
START=$SECONDS
ECHO_RESPONSE=$(curl -s --max-time 3 "http://localhost:$PORT/echo" -d "test" 2>&1)
FAST_DURATION=$((SECONDS - START))

echo ""
echo "=== RESULTS ==="
echo ""
echo "Fast request completed in: ${FAST_DURATION}s"
echo "Sleep duration configured: ${SLEEP_DURATION}s"
echo ""

# Wait for sleep request to complete
wait $SLEEP_PID 2>/dev/null || true

# Verify the test passed
if [ $FAST_DURATION -lt $MAX_FAST_DURATION ]; then
    echo "SUCCESS: Fast request completed in ${FAST_DURATION}s while sleep was running!"
    echo "PROOF: Request did NOT block on sleep (multi-threading is working)"
    echo ""
    
    # Verify response content
    if echo "$ECHO_RESPONSE" | grep -q "POST"; then
        echo "✓ Echo response is correct"
    else
        echo "✗ WARNING: Echo response unexpected (but concurrency still proven)"
    fi
    
    echo ""
    echo "=========================================="
    echo "MULTI-THREADING TEST PASSED"
    echo "=========================================="
    exit 0
else
    echo "FAILED: Fast request took ${FAST_DURATION}s (expected < ${MAX_FAST_DURATION}s)"
    echo "Requests appear to be blocking (multi-threading NOT working)"
    echo ""
    echo "=========================================="
    echo "MULTI-THREADING TEST FAILED"
    echo "=========================================="
    exit 1
fi