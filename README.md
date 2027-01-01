# NanoBook

NanoBook is a limit order book and matching engine that I am building in C++20.

I started this project to move beyond competitive-programming-style C++ and learn how to build a larger systems project. The main things I want to understand are data structure design, ownership and object lifetimes, deterministic testing, memory allocation, cache behavior, and honest performance measurement.

> **Status:** Work in progress. The reference engine currently supports limit orders, market orders, cancellation, and cancel-and-reinsert modification. It is not a complete exchange or production trading system.
>
> See the live checklist in [`ROADMAP.md`](ROADMAP.md) for completed work, the current focus, and remaining phases.

## Current behavior

The engine currently supports:

- Buy and sell limit orders
- Buy and sell market orders with discarded unfilled remainder
- Rejection of zero-quantity, invalid-price, and duplicate-active-ID limit orders
- Price-time priority
- FIFO matching between orders at the same price
- Full and partial fills
- Matching across the best available opposite price
- Trade records containing resting order ID, incoming order ID, price, and quantity
- Deterministic `Added`, `Reduced`, and `Removed` book-update events
- Unified command statuses and ordered event results
- Lookup of active orders by ID
- Best bid and best ask queries
- Cancellation of active bid and ask orders by ID
- Modification of price and quantity using cancel-and-reinsert semantics
- Immediate matching when a modified order crosses the spread

The current tests cover limit and market matching, cancellation, modification, and invalid commands. They check trade order, execution prices, quantities, remaining book state, unknown cancellation, invalid modification, FIFO priority after cancellation, priority loss after modification, market-order remainder behavior, and duplicate active IDs.

## Matching rules

NanoBook currently follows these rules:

1. Buyers consume the lowest eligible ask first.
2. Sellers consume the highest eligible bid first.
3. Orders at the same price execute in arrival order.
4. A trade executes at the resting order's price.
5. Any unfilled limit-order quantity remains in the book.
6. Cancelling an active order removes its remaining quantity without producing a trade.
7. Modification is implemented as cancel-and-reinsert, so the modified order loses its previous time priority.
8. Invalid or unknown modifications leave the original book state unchanged.

Prices and quantities are stored as integers. A `Price` represents ticks rather than a floating-point currency value.

## Reference architecture

The first implementation focuses on clarity and correctness:

- `std::map` stores sorted bid and ask price levels.
- `std::list` stores orders in FIFO order at each price.
- `std::unordered_map` maps an order ID to its side, price level, and list iterator.

This design makes the matching rules easier to reason about, but it uses node-based containers and dynamic memory allocation. It will be the baseline for a later optimized implementation.

## Build and run

Configure a normal development build:

```sh
cmake -S . -B build/cmake-debug -DCMAKE_BUILD_TYPE=Debug
cmake --build build/cmake-debug --parallel
ctest --test-dir build/cmake-debug --output-on-failure
```

Run the example program directly:

```sh
./build/cmake-debug/nanobook
```

Configure and run AddressSanitizer plus UndefinedBehaviorSanitizer:

```sh
cmake -S . -B build/cmake-sanitize \
    -DCMAKE_BUILD_TYPE=Debug \
    -DNANOBOOK_ENABLE_SANITIZERS=ON

cmake --build build/cmake-sanitize --parallel
ctest --test-dir build/cmake-sanitize --output-on-failure
```

The CMake project builds:

- `nanobook_reference`: reusable reference-engine static library.
- `nanobook`: current example executable.
- `nanobook_replay`: binary command-file writer/replay CLI.
- `reference_order_book_tests`: matching and command-behavior tests.
- `replay_tests`: replay, snapshot, and binary-codec tests.

Create and replay a demo binary command file:

```sh
./build/cmake-debug/nanobook_replay \
    --write-demo build/demo_commands.nbkc

./build/cmake-debug/nanobook_replay \
    build/demo_commands.nbkc
```

These are development and correctness builds, not benchmark builds.

## Project structure

```text
.clang-format                    Shared C++ formatting rules
CMakeLists.txt                   Build, test, and sanitizer configuration
README.md                        Project overview and build instructions
ROADMAP.md                       Live project checklist

include/nanobook/                Public C++ interface
├── types.hpp                   Orders, events, results, and snapshots
├── commands.hpp                Replayable command records and variant
├── reference_order_book.hpp    Reference-engine interface
├── replay.hpp                  Replay interface
├── command_codec.hpp           Binary-codec interface
└── command_file.hpp            Binary command-file I/O

src/                             Library implementations
├── reference_order_book.cpp
├── replay.cpp
├── command_codec.cpp
└── command_file.cpp

examples/
└── basic_matching.cpp          Small matching-engine example

tools/
└── nanobook_replay.cpp         Binary command-file replay CLI

tests/
├── reference_order_book_tests.cpp
└── replay_tests.cpp

benchmarks/
└── README.md                   Benchmark scope and measurement rules
```

## Roadmap

- [x] Define basic order and trade types
- [x] Implement limit-order matching on both sides
- [x] Test FIFO matching and partial fills at one price
- [x] Test matching across multiple price levels
- [x] Validate duplicate IDs, zero quantities, and invalid prices
- [x] Implement cancellation
- [x] Define and implement cancel-and-reinsert modification
- [x] Implement market orders
- [x] Add deterministic book-update events
- [x] Add deterministic command replay and binary command codec
- [x] Create a dedicated reference-engine test file
- [x] Add CMake, CTest, and sanitizer builds
- [ ] Implement a fixed-capacity, preallocated engine
- [ ] Differentially test both engines on identical command streams
- [ ] Verify allocations on the defined critical path
- [ ] Benchmark throughput and latency distributions

## Performance work

I am not publishing performance numbers yet. Any later comparison will run both implementations on the same deterministic workloads and record the workload configuration, compiler flags, machine details, sample size, repeated runs, and raw results.

The optimized version is planned to use preallocated order storage, indexed intrusive lists, and bounded contiguous price levels. The goal is to study the trade-offs rather than assume that the optimized design is faster before measuring it.

## Research direction

The reference and optimized engines will support a comparative study of allocation strategy and data layout. A possible follow-up experiment is to study how price-level sparsity affects dense and sparse book representations. These are research directions, not claims of novelty or measured results yet.
