#!/usr/bin/env bash
# Prints the single-client inputs covered by the golden tests, one per line,
# relative to the repo root. Multi-client scripts are left out on purpose:
# their output interleaves differently on every run (see M3's checker).
cd "$(dirname "$0")/../.."
ls tests/*.in tests/random/*.in
echo scripts/1-client-10k-transactions.in
