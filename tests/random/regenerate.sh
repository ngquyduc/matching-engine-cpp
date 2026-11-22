#!/usr/bin/env bash
# Regenerates the seeded random inputs in this folder. Output is deterministic.
set -euo pipefail
cd "$(dirname "$0")"
gen=../../scripts/gen_orders.py
$gen --seed 1 --orders 500  --instruments 1                    > seed1-1inst.in
$gen --seed 2 --orders 2000 --instruments 3                    > seed2-3inst.in
$gen --seed 3 --orders 5000 --instruments 10 --spread 20       > seed3-10inst-wide.in
$gen --seed 4 --orders 2000 --instruments 2 --cancel-prob 0.4  > seed4-cancel-heavy.in
$gen --seed 5 --orders 2000 --instruments 1 --max-count 5      > seed5-small-lots.in
