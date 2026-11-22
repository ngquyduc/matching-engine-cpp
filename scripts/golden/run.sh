#!/usr/bin/env bash
# Run one single-client input through ./engine and print its normalised output.
#
# Usage: scripts/golden/run.sh <input.in>
#
# - Keeps only B/S/C lines of the input (drops grader header lines such as
#   "1", "o", "x" that the course client rejects).
# - Starts the engine on a private socket, pipes the input through ./client,
#   waits until the engine's stdout has stopped growing, then stops it.
#   (The client exits as soon as it has written everything, which can be
#   before the engine has processed it, so we cannot stop on client exit.)
# - Strips the trailing timestamp field from each output line, since the
#   current engine stamps with steady_clock.
# - Exits non-zero if the engine wrote anything to stderr.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
ENGINE="${ENGINE:-$ROOT/engine}"
CLIENT="${CLIENT:-$ROOT/client}"
QUIET_MS="${QUIET_MS:-300}"     # stdout must be unchanged this long
POLL_MS=50

input="${1:?usage: run.sh <input.in>}"
[[ -f "$input" ]] || { echo "run.sh: no such file: $input" >&2; exit 2; }

tmp="$(mktemp -d "${TMPDIR:-/tmp}/golden.XXXXXX")"
engine_pid=""
cleanup() {
	if [[ -n "$engine_pid" ]] && kill -0 "$engine_pid" 2>/dev/null; then
		kill "$engine_pid" 2>/dev/null || true
		wait "$engine_pid" 2>/dev/null || true
	fi
	rm -rf "$tmp"
}
trap cleanup EXIT

sock="$tmp/sock"
grep -E '^[BSC] ' "$input" > "$tmp/in" || true

"$ENGINE" "$sock" > "$tmp/out" 2> "$tmp/err" &
engine_pid=$!

# Wait for the socket to appear (up to ~5 s).
for _ in $(seq 1 100); do
	[[ -S "$sock" ]] && break
	sleep 0.05
done
[[ -S "$sock" ]] || { echo "run.sh: engine did not create socket" >&2; exit 1; }

"$CLIENT" "$sock" < "$tmp/in"

# Wait until stdout has been quiet for QUIET_MS.
size_of() { wc -c < "$1" | tr -d ' '; }
last="$(size_of "$tmp/out")"
quiet=0
while (( quiet < QUIET_MS )); do
	sleep "$(awk "BEGIN { print $POLL_MS / 1000 }")"
	now="$(size_of "$tmp/out")"
	if [[ "$now" == "$last" ]]; then
		quiet=$(( quiet + POLL_MS ))
	else
		quiet=0
		last="$now"
	fi
done

kill "$engine_pid"
wait "$engine_pid" 2>/dev/null || true
engine_pid=""

if [[ -s "$tmp/err" ]]; then
	echo "run.sh: engine wrote to stderr:" >&2
	cat "$tmp/err" >&2
	exit 1
fi

# Drop the last field (timestamp).
sed -E 's/ [^ ]+$//' "$tmp/out"
