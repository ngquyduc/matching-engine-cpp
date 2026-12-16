#!/usr/bin/env bash
# Runs every expected-output input through build/replay (OrderBook alone, no
# engine, no sockets) and compares with tests/golden/<name>.out.
# Shows that OrderBook matches exactly like the engine. Build first: make test
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$ROOT"
REPLAY="${REPLAY:-build/replay}"

tmp="$(mktemp -d "${TMPDIR:-/tmp}/replay.XXXXXX")"
trap 'rm -rf "$tmp"' EXIT

pass=0 fail=0
while IFS= read -r input; do
	name="$(basename "$input" .in)"
	"$REPLAY" < "$input" > "$tmp/actual"
	if diff -u "tests/golden/$name.out" "$tmp/actual" > "$tmp/diff"; then
		pass=$(( pass + 1 ))
	else
		printf 'FAIL     %s\n' "$name"
		head -20 "$tmp/diff"
		fail=$(( fail + 1 ))
	fi
done < <(scripts/golden/inputs.sh)
printf 'replay: %d passed, %d failed\n' "$pass" "$fail"
(( fail == 0 ))
