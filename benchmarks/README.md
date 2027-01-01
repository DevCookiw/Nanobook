# Benchmarks

## Run

    sh benchmarks/run.sh

Builds in Release, runs the tests, generates three seeded workloads (1k, 10k and 100k resting
orders, 1M measured commands each) and saves the raw output under `build/results/`.
Close other programs first, plug in the laptop, and run it more than once.

On Linux, pin to one core: `taskset -c 1 sh benchmarks/run.sh`. macOS has no `taskset`.

## Reference engine baseline

Cloud VM (2 vCPU Intel Xeon 2.30 GHz, KVM), Ubuntu, GCC 13.3, CMake Release, seed 42, 5 runs.
These are not results from your machine. Rerun there before publishing anything.

| Resting orders | Median M cmds/s | p50 ns | p99 ns | p99.9 ns | Allocations per command |
|---:|---:|---:|---:|---:|---:|
| 1,000   | 7.42 | 136 | 378  | 557  | 3.40 |
| 10,000  | 7.05 | 150 | 452  | 728  | 3.36 |
| 100,000 | 3.49 | 255 | 1078 | 1723 | 3.38 |

This VM is noisy: a later session of the same code gave 4.71 M cmds/s at 10,000 orders instead
of 7.05, with p99 at 579 ns. Treat the table as a rough picture and ignore small differences.
Latency includes about 22-28 ns of clock overhead.

## What is measured

- Timed: `process_command` on commands already decoded in memory.
- Not timed: file I/O, decoding, prefill, workload generation.
- Throughput: one clock pair around the batch, including destruction of each result.
- Latency: a separate pass, one clock pair per command, result destroyed outside the timer.
- Allocations: counted by replacing global `operator new` inside the benchmark binary.

## Things to know

- **Percentiles.** p99.9 = 728 ns means 1 command in 1,000 took longer. Report it, not the mean.
- **Max** is mostly the operating system interrupting the process. Do not draw conclusions from it.
- **Timer resolution.** On Apple Silicon `steady_clock` typically steps in about 42 ns, so small
  latencies come out quantised. Trust throughput there, and take latency tables on Linux x86.
- **Book depth matters.** Cancel p50 went from 132 ns (1k) to 482 ns (100k). Cache misses on
  list and hash nodes are the likely cause, but this has not been measured yet.
- **The mix must balance.** 85% cancels with 10% adds is impossible over a long run, since you
  cannot cancel more orders than were added. This generator uses about 47% limit, 42% cancel,
  6% modify, 5% market. Modify and market orders are included so every path is exercised.
- **Synthetic is not real.** Uniform random cancels and a slowly moving mid are assumptions.
- **Baseline fairness.** `add_limit`, `add_market` and `cancel` copy the `events` vector on
  return. `std::move(events)` cut allocations from about 3.4 to 2.3 per command in a trial copy,
  with all tests passing. Speed gain was roughly 10% at 1k and 100k and not visible at 10k.
  Apply it before recording the official baseline.

## Hardware counters and flamegraph (Linux, ideally bare metal)

    taskset -c 1 perf stat -e cycles,instructions,branch-misses,cache-misses,L1-dcache-load-misses \
        build/release/benchmarks/bench_reference build/results/workload-10000.nbkc 10000 7
    perf record -g build/release/benchmarks/bench_reference build/results/workload-10000.nbkc 10000 7
    perf script | stackcollapse-perf.pl | flamegraph.pl > flame.svg

The two `.pl` scripts come from Brendan Gregg's FlameGraph repository. For usable stacks,
configure with `-DCMAKE_CXX_FLAGS="-g -fno-omit-frame-pointer"`. These counters cover the whole
process (loading, prefill, both passes), so compare engines on identical arguments only.
Virtual machines often do not expose cache counters. On macOS, use Instruments.

## Real data (later)

Nasdaq posts sample TotalView-ITCH 5.0 files at https://emi.nasdaq.com/ITCH/ (several GB each).
You would need a converter to `.nbkc` that keeps one symbol:

- `A`/`F` (add) to `LimitCommand`, `D` (delete) to `CancelCommand`.
- `U` (replace) to a cancel plus a new limit order with the new ID.
- `E`/`C` (execution) to a market order on the opposite side, then check the right ID filled.
- `X` (partial cancel) keeps queue priority at Nasdaq, but your `modify` loses it.
  This needs a separate `reduce` operation.

## Building Phase B

1. **Limits.** Suggested: 1,048,576 active orders, price ticks 0..65535.
2. **Capacity rule.** Add `CommandStatus::CapacityExceeded`. Reject only when the pool is full
   and the incoming limit order does not cross. A crossing order either fills completely or
   frees at least one slot first, so this check is enough and happens before any mutation.
3. **Order pool.** An array of slots with a free list, using `uint32_t` indices.
4. **Intrusive FIFO.** Each slot holds `prev`/`next`; each price level holds `head`/`tail`.
5. **Price levels.** One array per side, plus a bitmap of occupied ticks. A two or three level
   bitmap with `std::countr_zero`/`std::countl_zero` finds the next best price without scanning.
6. **ID lookup.** Fixed-size open addressing, linear probing, backward-shift deletion.
   O(1) on average, not in the worst case.
7. **Events.** The caller passes a fixed buffer. A large sweep can emit many events, so decide
   its size and check before mutating.
8. **Differential test** against the reference engine after every command, then benchmark the
   optimized engine on the same `.nbkc` files.

Learn in this order: cache lines and locality, object pools, intrusive lists, bit operations,
open addressing, then `perf`.
