#!/usr/bin/env bash
# Records tests/golden/<name>.out for every golden input.
# Each input is run RUNS times (default 3); if the runs disagree, nothing is
# saved for that input and the script fails, because a golden file is only
# useful if the engine is deterministic on it.
#
# Usage: scripts/golden/record.sh [input.in ...]   (default: all inputs)
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
cd "$ROOT"
RUNS="${RUNS:-3}"
mkdir -p tests/golden

if (( $# )); then inputs=("$@"); else
	inputs=(); while IFS= read -r f; do inputs+=("$f"); done < <(scripts/golden/inputs.sh)
fi

tmp="$(mktemp -d "${TMPDIR:-/tmp}/record.XXXXXX")"
trap 'rm -rf "$tmp"' EXIT

failed=0
for input in "${inputs[@]}"; do
	name="$(basename "$input" .in)"
	scripts/golden/run.sh "$input" > "$tmp/run1"
	stable=1
	for (( i = 2; i <= RUNS; i++ )); do
		scripts/golden/run.sh "$input" > "$tmp/run$i"
		if ! cmp -s "$tmp/run1" "$tmp/run$i"; then stable=0; fi
	done
	if (( stable )); then
		cp "$tmp/run1" "tests/golden/$name.out"
		printf 'recorded  %-40s %6d lines\n' "$name" "$(wc -l < "$tmp/run1")"
	else
		printf 'UNSTABLE  %s (runs differ, not saved)\n' "$name"
		failed=1
	fi
done
exit "$failed"
