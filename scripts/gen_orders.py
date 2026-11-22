#!/usr/bin/env python3
"""Seeded generator for single-client order streams.

Writes the course's single-client input format ("1", "o", orders, "x") so the
file also works with the course grader format. Same seed and arguments always
give the same file.

Prices are drawn close to a per-instrument mid price so that buys and sells
cross often, which exercises matching, partial fills and multi-level sweeps.
Cancels mostly target recent orders (often still resting), sometimes older
ones (often already filled), and sometimes ids that never exist.

Example:
    scripts/gen_orders.py --seed 1 --orders 2000 --instruments 3 > tests/random/seed1.in
"""

import argparse
import random
import sys

INSTRUMENTS = [
    "AAPL", "GOOG", "MSFT", "AMZN", "TSLA", "NVDA", "INTC", "CSCO",
    "ADBE", "PYPL", "NFLX", "CMCSA", "PEP", "TMO", "AVGO", "TXN",
]


def generate(rng: random.Random, orders: int, instruments: int,
             cancel_prob: float, spread: int, max_count: int) -> list[str]:
    names = INSTRUMENTS[:instruments]
    mids = {name: rng.randint(50, 5000) for name in names}

    lines = ["1", "o"]
    issued: list[int] = []
    next_id = 0
    missing_id = 1_000_000  # ids in this range are never used for orders

    for _ in range(orders):
        if issued and rng.random() < cancel_prob:
            roll = rng.random()
            if roll < 0.6:
                target = rng.choice(issued[-20:])   # recent: often still resting
            elif roll < 0.9:
                target = rng.choice(issued)         # any: often already filled
            else:
                target = missing_id                 # never existed
                missing_id += 1
            lines.append(f"C {target}")
            continue

        name = rng.choice(names)
        mid = mids[name]
        # Small random walk so the book drifts instead of sitting still.
        mids[name] = max(spread + 1, mid + rng.randint(-1, 1))
        side = rng.choice("BS")
        price = max(1, mid + rng.randint(-spread, spread))
        count = rng.randint(1, max_count)
        lines.append(f"{side} {next_id} {name} {price} {count}")
        issued.append(next_id)
        next_id += 1

    lines.append("x")
    return lines


def main() -> int:
    p = argparse.ArgumentParser(description=__doc__,
                                formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--seed", type=int, required=True)
    p.add_argument("--orders", type=int, default=1000,
                   help="number of commands (orders plus cancels)")
    p.add_argument("--instruments", type=int, default=3,
                   help=f"1-{len(INSTRUMENTS)}")
    p.add_argument("--cancel-prob", type=float, default=0.15)
    p.add_argument("--spread", type=int, default=5,
                   help="prices are mid +/- spread")
    p.add_argument("--max-count", type=int, default=100)
    args = p.parse_args()

    if not 1 <= args.instruments <= len(INSTRUMENTS):
        p.error(f"--instruments must be 1-{len(INSTRUMENTS)}")

    rng = random.Random(args.seed)
    lines = generate(rng, args.orders, args.instruments, args.cancel_prob,
                     args.spread, args.max_count)
    sys.stdout.write("\n".join(lines) + "\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
