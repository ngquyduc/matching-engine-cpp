#!/usr/bin/env bash
# Runs every golden input and diffs the output against tests/golden/<name>.out.
# Exits non-zero if any output differs or any golden file is missing.
#
# Usage: scripts/golden/check.sh [input.in ...]   (default: all inputs)
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$ROOT"

if (( $# )); then inputs=("$@"); else
	inputs=(); while IFS= read -r f; do inputs+=("$f"); done < <(scripts/golden/inputs.sh)
fi

tmp="$(mktemp -d "${TMPDIR:-/tmp}/check.XXXXXX")"
trap 'rm -rf "$tmp"' EXIT

pass=0 fail=0
for input in "${inputs[@]}"; do
	name="$(basename "$input" .in)"
	expected="tests/golden/$name.out"
	if [[ ! -f "$expected" ]]; then
		printf 'MISSING  %s (run scripts/golden/record.sh)\n' "$name"
		fail=$(( fail + 1 )); continue
	fi
	if ! scripts/golden/run.sh "$input" > "$tmp/actual"; then
		printf 'ERROR    %s (engine run failed)\n' "$name"
		fail=$(( fail + 1 )); continue
	fi
	if diff -u "$expected" "$tmp/actual" > "$tmp/diff"; then
		pass=$(( pass + 1 ))
	else
		printf 'FAIL     %s\n' "$name"
		head -20 "$tmp/diff"
		fail=$(( fail + 1 ))
	fi
done
printf '%d passed, %d failed\n' "$pass" "$fail"
(( fail == 0 ))
