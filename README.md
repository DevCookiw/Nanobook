# NanoBook

NanoBook is a single-threaded, deterministic limit order book and matching engine that I am building in C++20.

I started this project to move beyond competitive-programming-style C++ and learn how to build a larger systems project. The main subjects I am focusing on are data structure design, ownership and object lifetimes, deterministic testing, binary formats, memory allocation, cache behavior, and honest performance measurement.

> **Status:** Work in progress. The reference engine and its correctness infrastructure are complete. The fixed-capacity optimized engine, differential workload generator, and benchmarks are still pending. NanoBook is an educational project, not a production exchange.
>
> The live implementation checklist is in [`ROADMAP.md`](ROADMAP.md).

## Current behavior

The reference engine currently supports:

- Buy and sell limit orders
- Buy and sell market orders
- Strict price-time priority
- FIFO execution within each price level
- Full and partial fills
- Matching across multiple price levels
- Cancellation by active order ID
- Price and quantity modification using cancel-and-reinsert semantics
- Loss of time priority after a successful modification
- Immediate matching when a modified order crosses the spread
- Rejection of zero quantities, invalid prices, duplicate active IDs, and unknown IDs
- Best bid, best ask, active-order lookup, and deterministic book snapshots

Every operation returns a `CommandResult` containing:

- A `CommandStatus`, such as `Accepted`, `DuplicateOrderId`, `UnknownOrderId`, `InvalidPrice`, or `InvalidQuantity`
- An ordered sequence of `Trade` and `BookUpdate` events

Book updates use three types:

- `Added`: an unfilled limit-order remainder entered the book
- `Reduced`: a resting order was partially filled
- `Removed`: a resting order was fully filled, cancelled, or removed by modification

The canonical event order for a match is:

```text
Trade → Reduced or Removed
```

If the incoming limit order still has quantity afterward, its final event is `Added`. Market-order remainders never rest and are discarded.

The test suite covers matching on both sides, FIFO, multiple prices, full and partial fills, validation, cancellation, modification, event ordering, market-order remainder behavior, deterministic replay, snapshots, binary round trips, corrupt input, and command-file I/O.

## Matching rules

NanoBook currently follows these rules:

1. An incoming buy consumes the lowest eligible ask first.
2. An incoming sell consumes the highest eligible bid first.
3. Orders at the same price execute in arrival order.
4. A trade executes at the resting order's price.
5. Any unfilled limit-order quantity rests at its limit price.
6. Any unfilled market-order quantity is discarded.
7. Cancelling an active order removes its remaining quantity without producing a trade.
8. Modification is cancel-and-reinsert, so the replacement receives new time priority.
9. Invalid or unknown commands do not partially mutate the book.
10. Prices and quantities are integers; `Price` represents ticks rather than floating-point currency.

For example:

```text
Sell 1: 5 at 101
Sell 2: 4 at 101
Buy 3:  7 at 102
```

produces:

```text
Trade:   resting 1, incoming 3, quantity 5 at 101
Removed: order 1
Trade:   resting 2, incoming 3, quantity 2 at 101
Reduced: order 2 to quantity 2
```

## Reference architecture

The reference implementation prioritizes clarity and correctness:

- `std::map` stores sorted bid and ask price levels.
- `std::list` stores resting orders in FIFO order at each price.
- `std::unordered_map` maps an order ID to its side, price, and list iterator.
- `std::variant` stores commands and emitted event alternatives without inheritance.
- `CommandResult` gives every operation one consistent status-and-events interface.

The maps own price-level queues, the lists own resting `Order` values, and the ID index stores navigation information rather than duplicate orders. A stored list iterator allows direct unlinking once the price level has been found.

This architecture uses node-based containers and dynamic allocation. It is intentionally the correctness baseline for a later fixed-capacity implementation using preallocated order slots, intrusive indexed queues, bounded price levels, and allocation-free event output.

Deterministic replay stores engine requests as command records:

```text
LimitCommand
MarketCommand
CancelCommand
ModifyCommand
```

The replay path is:

```text
binary command file
    → bounds-checked decoder
    → vector of Command variants
    → std::visit dispatcher
    → ReferenceOrderBook
    → ordered CommandResult log
    → stable final BookSnapshot
```

The NanoBook command format is project-specific. It has a magic header, explicit version, command count, type tags, and fixed-width little-endian fields. It is not a NASDAQ ITCH or LOBSTER parser.

## Build and run

Requirements:

- A C++20 compiler
- CMake 3.20 or newer
- CTest, included with CMake

Configure, build, and test a normal Debug build:

```sh
cmake -S . -B build/cmake-debug -DCMAKE_BUILD_TYPE=Debug
cmake --build build/cmake-debug --parallel
ctest --test-dir build/cmake-debug --output-on-failure
```

Run the basic matching example:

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

- `nanobook_reference`: reusable reference-engine static library
- `nanobook`: basic matching example
- `nanobook_replay`: binary command-file writer and replay CLI
- `reference_order_book_tests`: matching, validation, lifecycle, and event tests
- `replay_tests`: replay, snapshot, codec, corrupt-input, and file-I/O tests

Create and replay a demo binary command file:

```sh
./build/cmake-debug/nanobook_replay \
    --write-demo build/demo_commands.nbkc

./build/cmake-debug/nanobook_replay \
    build/demo_commands.nbkc
```

Example replay summary:

```text
Replay complete
commands: 4
rejected: 0
trades: 2
book updates: 5
active bids: 0
active asks: 0
best bid: none
best ask: none
```

These are correctness and development builds, not benchmark builds.

## Project structure

```text
.clang-format                    Shared C++ formatting rules
CMakeLists.txt                   Build, test, and sanitizer configuration
README.md                        Project overview and build instructions
ROADMAP.md                       Live implementation checklist

include/nanobook/                Public C++ interface
├── types.hpp                   Orders, events, results, and snapshots
├── commands.hpp                Replayable command records and variant
├── reference_order_book.hpp    Reference-engine interface
├── replay.hpp                  Replay interface
├── command_codec.hpp           Binary codec interface
└── command_file.hpp            Binary command-file I/O

src/                             Library implementations
├── reference_order_book.cpp
├── replay.cpp
├── command_codec.cpp
└── command_file.cpp

examples/
└── basic_matching.cpp          Basic matching example

tools/
└── nanobook_replay.cpp         Binary command-file replay CLI

tests/
├── reference_order_book_tests.cpp
└── replay_tests.cpp

benchmarks/
└── README.md                   Benchmark scope and measurement rules
```

Generated build output belongs under `build/` and is ignored by Git. Large or licensed market datasets will also remain outside the repository.

## Roadmap

Phase A, the reference-engine correctness baseline, is complete:

- [x] Limit, market, cancel, and modify operations
- [x] Ordered trade and book-update events
- [x] Unified command statuses and results
- [x] Input validation without partial mutation
- [x] Deterministic command replay and stable snapshots
- [x] Versioned binary command codec and file I/O
- [x] CMake, CTest, normal tests, and sanitizer tests

The main remaining phases are:

- [ ] Fixed-capacity preallocated engine
- [ ] Intrusive indexed order queues
- [ ] Bounded contiguous price levels and occupied-level discovery
- [ ] Fixed-capacity order-ID lookup
- [ ] Allocation-free event output
- [ ] Differential testing against the reference engine
- [ ] Stateful deterministic workload generation
- [ ] Throughput, latency, allocation, and cache benchmarks

Detailed tasks and current focus are tracked in [`ROADMAP.md`](ROADMAP.md).

## Performance work

No performance results are published yet. The example numbers in the original project brief are illustrative and are not NanoBook measurements.

The benchmark plan is to:

- Pre-generate identical deterministic workloads for both engines
- Keep workload generation, file I/O, and console output outside timed regions
- Use optimized release builds and warm-up runs
- Measure throughput and p50, p90, p99, and p99.9 latency
- Verify hot-path allocations rather than infer them from the design
- Record workload seeds, compiler flags, operating system, and hardware
- Retain raw results and report unsuccessful optimizations honestly

The optimized engine will be compared against the reference engine only after differential testing shows equivalent statuses, ordered events, and final snapshots.

## Research direction

The reference and optimized engines provide a basis for studying how allocation strategy and data layout affect matching-engine behavior and performance.

A possible follow-up experiment is the effect of price-level sparsity on dense and sparse representations. That question will require controlled workloads, related-work review, repeated measurements, and an honest discussion of memory and latency trade-offs. It is a research direction, not a claim of novelty or publishable results yet.
