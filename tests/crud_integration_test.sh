#!/bin/bash

# Exit immediately if a command exits with a non-zero status.
set -e

# Determine build dir (cover both normal and coverage builds)
BUILD_DIR="build"
if [ -d "build_coverage" ]; then
    BUILD_DIR="build_coverage"
fi

# --- Configuration ---
SERVER_BINARY=./${BUILD_DIR}/bin/webserver
CONFIG_FILE=./${BUILD_DIR}/crud_test_config.conf
PORT=8088
BASE_URL="http://localhost:$PORT"
DATA_PATH="./${BUILD_DIR}/crud_test_data"
PID_FILE=./${BUILD_DIR}/crud_server.pid

# --- Cleanup Function ---
# Ensures the server is killed and temporary files are removed on exit.
cleanup() {
    echo "--- Cleaning up ---"
    if [ -f $PID_FILE ]; then
        echo "Stopping server (PID: $(cat $PID_FILE))..."
        kill $(cat $PID_FILE) || true # Ignore error if already stopped
        rm -f $PID_FILE
    fi
    echo "Removing temporary files..."
    rm -f $CONFIG_FILE
    rm -rf $DATA_PATH
    echo "Cleanup complete."
}

# Register the cleanup function to run on script exit.
trap cleanup EXIT

# --- Test Execution ---

# 1. Create a config file for the server to use.
echo "--- Creating test config file at $CONFIG_FILE ---"
cat > $CONFIG_FILE <<EOF
server {
  listen $PORT;
  
  location /api {
    handler CRUDHandler;
    data_path "$DATA_PATH" ;
  }

  location /api2 {
    handler CRUDHandler;
  }
}
EOF

# 2. Start the server in the background.
echo "--- Starting server on port $PORT ---"
$SERVER_BINARY $CONFIG_FILE &
echo $! > $PID_FILE
sleep 1 # Give the server a moment to start.

# 3. Create an entity.
echo "--- STEP 1: Creating a new user entity ---"
CREATE_RESPONSE=$(curl -s -w "%{http_code}" -X POST -H "Content-Type: application/json" -d '{"name":"John Doe","email":"john.doe@example.com"}' ${BASE_URL}/api/users)
CREATE_HTTP_CODE=${CREATE_RESPONSE: -3}
CREATE_BODY=${CREATE_RESPONSE:0:${#CREATE_RESPONSE}-3}

if [ "$CREATE_HTTP_CODE" -ne 201 ]; then
    echo "FAIL: Expected HTTP 201 Created, but got $CREATE_HTTP_CODE. Body: $CREATE_BODY"
    exit 1
fi

USER_ID=$(echo $CREATE_BODY | grep -o -E '[0-9]+')
echo "SUCCESS: Entity created with ID: $USER_ID"

# 4. Retrieve the entity and verify its content.
echo "--- STEP 2: Retrieving user $USER_ID ---"
RETRIEVE_RESPONSE=$(curl -s -w "%{http_code}" ${BASE_URL}/api/users/${USER_ID})
RETRIEVE_HTTP_CODE=${RETRIEVE_RESPONSE: -3}
RETRIEVE_BODY=${RETRIEVE_RESPONSE:0:${#RETRIEVE_RESPONSE}-3}

if [ "$RETRIEVE_HTTP_CODE" -ne 200 ] || [ "$RETRIEVE_BODY" != '{"name":"John Doe","email":"john.doe@example.com"}' ]; then
    echo "FAIL: Could not retrieve or verify the entity. Code: $RETRIEVE_HTTP_CODE, Body: $RETRIEVE_BODY"
    exit 1
fi
echo "SUCCESS: Retrieved entity matches original content."

# 5. Delete the entity.
echo "--- STEP 3: Deleting user $USER_ID ---"
DELETE_CODE=$(curl -s -o /dev/null -w "%{http_code}" -X DELETE ${BASE_URL}/api/users/${USER_ID})
if [ "$DELETE_CODE" -ne 200 ]; then echo "FAIL: Expected HTTP 200 on delete, got $DELETE_CODE"; exit 1; fi
echo "SUCCESS: Delete request returned 200 OK."

# 6. Verify the entity is gone.
echo "--- STEP 4: Verifying user $USER_ID is deleted ---"
VERIFY_CODE=$(curl -s -o /dev/null -w "%{http_code}" ${BASE_URL}/api/users/${USER_ID})
if [ "$VERIFY_CODE" -ne 404 ]; then echo "FAIL: Expected HTTP 404 after delete, got $VERIFY_CODE"; exit 1; fi
echo "SUCCESS: Verified entity is no longer retrievable (404 Not Found)."

# 7. Return a 500 Internal Server Error on missing server config arguments
echo "--- STEP 5: Testing 500 Internal Server Error on missing server config arguments---"
SERVER_RESPONSE=$(curl -s -w "%{http_code}" -X POST -H "Content-Type: application/json" -d '{"name":"John Doe","email":"john.doe@example.com"}' ${BASE_URL}/api2/users)
SERVER_HTTP_CODE=${SERVER_RESPONSE: -3}

if [ "$SERVER_HTTP_CODE" -ne 500 ]; then
    echo "FAIL: Expected HTTP 500 Internal Server Error, but got $SERVER_HTTP_CODE."
    exit 1
else
    echo "SUCCESS: Returned 500 Internal Server for bad server config."
fi


echo -e "\n✅ CRUD INTEGRATION TEST PASSED ✅"
exit 0