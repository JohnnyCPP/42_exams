#!/usr/bin/env bash


# smoke_test.sh — smoke test for mini_serv
#
# Usage:
#   ./smoke_test.sh            # uses PORT=8080
#   PORT=9000 ./smoke_test.sh  # custom port


set -u

PORT="${PORT:-8080}"
SERVER=./mini_serv
TMPDIR="$(mktemp -d)"
trap 'rm -rf "$TMPDIR"; kill $(jobs -p) 2>/dev/null' EXIT

PASS=0
FAIL=0

pass() { echo "  PASS: $1"; PASS=$((PASS + 1)); }
fail() { echo "  FAIL: $1"; FAIL=$((FAIL + 1)); }

# Wait until a file contains a given string (with timeout)
# usage: wait_for <file> <pattern> <timeout_seconds>
wait_for() {
    local file="$1" pat="$2" timeout="${3:-2}" waited=0
    while [ "$waited" -lt "$((timeout * 10))" ]; do
        grep -q "$pat" "$file" 2>/dev/null && return 0
        sleep 0.1
        waited=$((waited + 1))
    done
    return 1
}

# ---------------------------------------------------------------------------
# Start the server
# ---------------------------------------------------------------------------
echo "== Starting server on port $PORT =="
$SERVER "$PORT" &
SERVER_PID=$!
sleep 0.3

if ! kill -0 "$SERVER_PID" 2>/dev/null; then
    echo "Server failed to start"
    exit 1
fi

# ---------------------------------------------------------------------------
# Test 1: argument validation (separate server instances, not the running one)
# ---------------------------------------------------------------------------
echo
echo "== Test 1: argument validation =="
echo
OUT=$($SERVER 2>&1)
if [ "$OUT" = "Wrong number of arguments" ]; then
    pass "no args → Wrong number of arguments"
else
    fail "no args → expected 'Wrong number of arguments', got '$OUT'"
fi

OUT=$($SERVER 1 2 3 2>&1)
if [ "$OUT" = "Wrong number of arguments" ]; then
    pass "too many args → Wrong number of arguments"
else
    fail "too many args → expected 'Wrong number of arguments', got '$OUT'"
fi

# ---------------------------------------------------------------------------
# Test 2: two clients connect; second client's arrival announced to first
# ---------------------------------------------------------------------------
echo
echo "== Test 2: two clients connect =="
echo
nc 127.0.0.1 "$PORT" > "$TMPDIR/c0" &
C0_PID=$!
sleep 0.2
nc 127.0.0.1 "$PORT" > "$TMPDIR/c1" &
C1_PID=$!
sleep 0.3

if wait_for "$TMPDIR/c0" "server: client 1 just arrived" 2; then
    pass "c0 sees c1 arrival"
else
    fail "c0 should see 'server: client 1 just arrived'"
    echo "    --- c0 contents ---"; cat "$TMPDIR/c0"
fi

if [ ! -s "$TMPDIR/c1" ]; then
    pass "c1 receives nothing on connect (no self-announcement)"
else
    fail "c1 should be empty (no self-announcement), got:"
    cat "$TMPDIR/c1"
fi

# ---------------------------------------------------------------------------
# Test 3: c2 sends a message; c1 receives it, c2 does not receive it back
# ---------------------------------------------------------------------------
echo
echo "== Test 3: message relay c2 → c1 =="
echo
printf 'hello\n' | nc 127.0.0.1 "$PORT" > "$TMPDIR/c2" &
C2_PID=$!
sleep 0.3

# Wait a bit for the message to propagate
sleep 0.3

if wait_for "$TMPDIR/c1" "client 2: hello" 2; then
    pass "c1 receives 'client 2: hello'"
else
    fail "c1 should receive 'client 2: hello'"
    echo "    --- c1 contents ---"; cat "$TMPDIR/c1"
fi

# c2 should NOT receive its own message back
if grep -q "client 2: hello" "$TMPDIR/c2" 2>/dev/null; then
    fail "c2 should NOT receive its own message"
else
    pass "c2 does not receive its own message"
fi

# ---------------------------------------------------------------------------
# Test 4: multiline message in a single send
# ---------------------------------------------------------------------------
echo
echo "== Test 4: multiline message =="
echo
printf 'a\nb\nc\n' | nc 127.0.0.1 "$PORT" &
C3_PID=$!
sleep 0.4

for line in a b c; do
    if wait_for "$TMPDIR/c1" "client 3: $line" 2; then
        pass "c1 receives 'client 3: $line' (multiline split)"
    else
        fail "c1 should receive 'client 3: $line'"
    fi
done

# ---------------------------------------------------------------------------
# Test 5: partial message across two sends (split line)
# ---------------------------------------------------------------------------
echo
echo "== Test 5: split line across sends =="
echo
(
    printf 'hel'
    sleep 0.3
    printf 'lo\n'
) | nc 127.0.0.1 "$PORT" &
C4_PID=$!
sleep 0.8

if wait_for "$TMPDIR/c1" "client 4: hello" 2; then
    pass "c1 receives 'client 4: hello' (reassembled from two sends)"
else
    fail "c1 should receive 'client 4: hello' after split send"
    echo "    --- c1 contents ---"; cat "$TMPDIR/c1"
fi

# ---------------------------------------------------------------------------
# Test 6: client disconnect → leave message
# ---------------------------------------------------------------------------
echo
echo "== Test 6: disconnect → leave message =="
echo
kill "$C1_PID" 2>/dev/null
sleep 0.4

if wait_for "$TMPDIR/c0" "server: client 1 just left" 2; then
    pass "c0 sees 'server: client 1 just left'"
else
    fail "c0 should see 'server: client 1 just left'"
    echo "    --- c0 contents ---"; cat "$TMPDIR/c0"
fi

# ---------------------------------------------------------------------------
# Test 7: client ID increments on reconnect
# ---------------------------------------------------------------------------
echo
echo "== Test 7: ID increments on reconnect =="
echo
nc 127.0.0.1 "$PORT" > "$TMPDIR/c5" &
C5_PID=$!
sleep 0.3

if wait_for "$TMPDIR/c0" "server: client 5 just arrived" 2; then
    pass "c0 sees 'server: client 5 just arrived'"
else
    fail "c0 should see 'server: client 5 just arrived'"
    echo "    --- c0 contents ---"; cat "$TMPDIR/c0"
fi

# ---------------------------------------------------------------------------
# Teardown + summary
# ---------------------------------------------------------------------------
kill "$C0_PID" "$C2_PID" "$C3_PID" "$C4_PID" "$C5_PID" 2>/dev/null
kill "$SERVER_PID" 2>/dev/null
sleep 0.2

echo
echo "=============================="
echo "  PASS: $PASS"
echo "  FAIL: $FAIL"
echo "=============================="

[ "$FAIL" -eq 0 ]
