# NanoBook

NanoBook is a limit order book and matching engine that I am building in C++20.

I started this project to move beyond competitive-programming-style C++ and learn how to build a larger systems project. The main things I want to understand are data structure design, ownership and object lifetimes, deterministic testing, memory allocation, cache behavior, and honest performance measurement.

> **Status:** Work in progress. The reference engine currently supports basic limit-order matching. It is not a complete exchange or production trading system.

## Current behavior

The engine currently supports:

- Buy and sell limit orders
- Price-time priority
- FIFO matching between orders at the same price
- Full and partial fills
- Matching across the best available opposite price
- Trade records containing resting order ID, incoming order ID, price, and quantity
- Lookup of active orders by ID
- Best bid and best ask queries

The current tests cover an incoming buy matching resting asks and an incoming sell matching resting bids. They check trade order, execution prices, quantities, and the remaining book state.

## Matching rules

NanoBook currently follows these rules:

1. Buyers consume the lowest eligible ask first.
2. Sellers consume the highest eligible bid first.
3. Orders at the same price execute in arrival order.
4. A trade executes at the resting order's price.
5. Any unfilled limit-order quantity remains in the book.

Prices and quantities are stored as integers. A `Price` represents ticks rather than a floating-point currency value.

## Reference architecture

The first implementation focuses on clarity and correctness:

- `std::map` stores sorted bid and ask price levels.
- `std::list` stores orders in FIFO order at each price.
- `std::unordered_map` maps an order ID to its side, price level, and list iterator.

This design makes the matching rules easier to reason about, but it uses node-based containers and dynamic memory allocation. It will be the baseline for a later optimized implementation.

## Build and run

The project currently uses a direct Clang command while the build and test structure is still being developed.

```sh
mkdir -p build

clang++ -std=c++20 -Wall -Wextra -Wpedantic -g \
    src/main.cpp src/reference_order_book.cpp \
    -o build/nanobook

./build/nanobook
```

Expected output:

```text
All NanoBook tests passed
```

This is a development build, not a benchmark build.

## Project structure

```text
src/
├── main.cpp                    Current assertion-based tests
├── types.hpp                   Shared order and trade types
├── reference_order_book.hpp    Reference engine interface and storage
└── reference_order_book.cpp    Reference engine implementation
```

## Roadmap

- [x] Define basic order and trade types
- [x] Implement limit-order matching on both sides
- [x] Test FIFO matching and partial fills at one price
- [ ] Test matching across multiple price levels
- [ ] Validate duplicate IDs, zero quantities, and invalid prices
- [ ] Implement cancellation
- [ ] Define and implement modification behavior
- [ ] Implement market orders
- [ ] Add book-update events
- [ ] Add deterministic command replay
- [ ] Move tests into a dedicated test target
- [ ] Add a CMake build
- [ ] Implement a fixed-capacity, preallocated engine
- [ ] Differentially test both engines on identical command streams
- [ ] Verify allocations on the defined critical path
- [ ] Benchmark throughput and latency distributions

## Performance work

I am not publishing performance numbers yet. Any later comparison will run both implementations on the same deterministic workloads and record the workload configuration, compiler flags, machine details, sample size, repeated runs, and raw results.

The optimized version is planned to use preallocated order storage, indexed intrusive lists, and bounded contiguous price levels. The goal is to study the trade-offs rather than assume that the optimized design is faster before measuring it.

## Research direction

The reference and optimized engines will support a comparative study of allocation strategy and data layout. A possible follow-up experiment is to study how price-level sparsity affects dense and sparse book representations. These are research directions, not claims of novelty or measured results yet.
