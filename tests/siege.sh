#!/usr/bin/env bash

set -u
binary=${1:-./webserv}
seconds=${2:-10}
directory=$(mktemp -d)
port=18099

if ! command -v siege >/dev/null; then
	echo "siege is not installed"
	exit 1
fi
mkdir "$directory/www"
touch "$directory/www/empty.html"
echo "server { listen 127.0.0.1:$port; root $directory/www; }" \
	> "$directory/siege.conf"
"$binary" "$directory/siege.conf" > /dev/null &
server=$!
trap 'kill $server; wait $server; rm -rf "$directory"' EXIT
until curl -s -o /dev/null "http://127.0.0.1:$port/empty.html"; do
	kill -0 $server || exit 1
	sleep 0.1
done

memory() { awk '/VmRSS/ {print $2}' "/proc/$server/status"; }
before=$(memory)
siege -b -c 100 -t "${seconds}S" "http://127.0.0.1:$port/empty.html" 2>&1 \
	| tee "$directory/log" | grep -iE 'transactions|availability|rate|failed'
echo "server memory: $before kB before, $(memory) kB after"
echo "connections still open: $(ls "/proc/$server/fd" | wc -l) descriptors"
availability=$(grep -i availability "$directory/log" | tr -dc '0-9.')
awk -v value="$availability" 'BEGIN { exit !(value > 99.5) }'
