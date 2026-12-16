# Exchange Matching Engine in C++

## Author

Nguyen Quy Duc

The first version was a CS3211 assignment, written with Nguyen Van Binh. Everything after that is mine.

## Why I'm still working on this

I liked this project a lot when I did it for class. Now I'm using it to practise C++ again. I want to see how far I can take it.

## Progress

| # | Step | Status |
|---|---|---|
| 1 | Save expected outputs for tests | Done |
| 2 | New order book with faster cancel; market, IOC, FOK and replace orders | In progress: book and tests done, new order types next |
| 3 | Simple reference engine to compare against; random tests; multi-client tests | Planned |
| 4 | Clean up the engine and fix input bugs | In progress: no globals, input checks, duplicate ids done |
| 5 | Faster output | Planned |
| 6 | CMake and CI | Planned |
| 7 | Benchmarks | Planned |
| 8 | Two ways to run orders in parallel: one thread per instrument group, and finer locks | Planned |
| 9 | Faster data layout | Planned |
| 10 | Final write-up with results | Planned |

The sections below "Tests" describe the old course version.

## Tests

```bash
make test
```

This runs three things:

1. Unit tests for the order book (`tests/order_book_test.cpp`).
2. Replay: 17 input files go through the order book alone, with no engine and no sockets. Each output must match the saved one in `tests/golden/`.
3. The same 17 files go through the real engine over sockets (`scripts/golden/check.sh`). Timestamps are ignored.

To save new expected outputs after an intended change: `scripts/golden/record.sh`.

Multi-client tests come in step 3.

## Overview

This project showcases a robust exchange matching engine implemented in C++. Designed with efficiency and concurrency in mind, our engine effectively handles asynchronous BUY and SELL requests while ensuring data integrity and quick access to order information.

## Key Features

### Data Structures

- **Order Lookup (`unordered_map`)**: Maps `order_id` to `pair<instrument, is_buy>`, allowing for rapid existence checks and retrieval of order details.
  
- **Instrument Lookup (`unordered_map`)**: Links instruments to their respective `InstrumentBook` objects for quick access and validation.

- **InstrumentBook Struct**: Holds all `Order` objects for an instrument, utilizing `priority_queues` for both buy and sell orders, ensuring sorted access by price and time.

- **Order Struct**: Captures essential order details, including `order_id`, `price`, `count`, `timestamp`, and more, facilitating easy management and processing.

### Synchronization Primitives

We implement mutexes and manual locks to safeguard our global data structures, preventing race conditions and ensuring reliable operations:

- **Order Lookup Mutex**: Protects the `orderLookup` map.
  
- **Instrument Lookup Mutex**: Safeguards the `instrumentLookup` map.

- **InstrumentBook Mutexes**: Each `InstrumentBook` has its own mutex to manage concurrent access to buy and sell orders.

### Concurrency Model

Our engine employs **instrument-level concurrency**, enabling simultaneous processing of orders across different instruments. This is achieved by locking each `InstrumentBook` individually, allowing for efficient operations without unnecessary delays.

For example, when processing orders for `AAPL` and `GOOG`, our system locks only the necessary resources, significantly enhancing throughput and reducing bottlenecks.

### Testing Methodology

To ensure robustness, we employed:

- **ThreadSanitizer (TSan)**: To detect and resolve potential data races and threading issues during compilation.

- **AddressSanitizer (ASan)**: To identify memory-related errors like out-of-bounds accesses.

- **Test Case Generation**: Using a custom Python script, we generated diverse test scenarios, scaling from single-client tests to multi-client simulations with varying instrument and order counts.

This approach guarantees our matching engine is not only efficient but also reliable and scalable, making it an excellent fit for real-world trading environments.