#!/usr/bin/env bash
#
# Short siege benchmark against the release binary.
#
# Starts webserv on an ephemeral loopback port with a temporary document root,
# runs `siege -b` for 10 seconds with 20 clients, checks the reported
# availability against 99.5 %, and always stops the server.
#
# Requires siege (provided by the Nix dev shell).

set -u

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT" || exit 1

PORT="$("${PYTHON:-python3}" - <<'PY'
import socket
sock = socket.socket()
sock.bind(("127.0.0.1", 0))
print(sock.getsockname()[1])
sock.close()
PY
)"

WORK="$(mktemp -d "${TMPDIR:-/tmp}/webserv-siege-XXXXXX")"
mkdir -p "$WORK/www"
printf '<!DOCTYPE html>\n<h1>siege</h1>\n' > "$WORK/www/index.html"
cat > "$WORK/siege.conf" <<EOF
server {
	listen 127.0.0.1:$PORT;
	root $WORK/www;
}
EOF

./webserv "$WORK/siege.conf" >"$WORK/server.log" 2>&1 &
SERVER_PID=$!
trap 'kill -TERM "$SERVER_PID" 2>/dev/null; wait "$SERVER_PID" 2>/dev/null' EXIT

sleep 0.5
if ! kill -0 "$SERVER_PID" 2>/dev/null; then
	echo "siege: server failed to start"
	cat "$WORK/server.log"
	exit 1
fi

OUTPUT="$WORK/siege.log"
siege -b -t10s -c20 "http://127.0.0.1:$PORT/" >"$OUTPUT" 2>&1
STATUS=$?

grep -E "Availability|Transactions|Elapsed|Response time" "$OUTPUT" || true
if [ "$STATUS" -ne 0 ]; then
	echo "siege: benchmark failed (status $STATUS)"
	cat "$OUTPUT"
	exit 1
fi
mkdir -p reports
cp "$OUTPUT" reports/siege.log

AVAILABILITY="$(sed -n 's/^Availability:[[:space:]]*\([0-9.]*\).*/\1/p' "$OUTPUT" | tail -1)"
if [ -z "$AVAILABILITY" ]; then
	echo "siege: cannot read availability from the report"
	exit 1
fi

"${PYTHON:-python3}" - "$AVAILABILITY" <<'PY'
import sys
value = float(sys.argv[1])
if value < 99.5:
    print("siege: availability %.2f%% is below 99.5%%" % value)
    sys.exit(1)
print("siege: availability %.2f%% (gate 99.5%%)" % value)
PY
