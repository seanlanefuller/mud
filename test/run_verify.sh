#!/bin/bash
fuser -k 4000/tcp || true
bin/world_server -v > server.log 2>&1 &
SERVER_PID=$!
sleep 5
python3 test_growth.py
RET=$?
kill $SERVER_PID
exit $RET
