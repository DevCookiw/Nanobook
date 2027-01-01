# Benchmarks

Benchmark code and reproducible results will live here after the optimized engine and differential tests are complete.

Planned contents:

- Identical pre-generated workloads for both engines
- Throughput measurements
- p50, p90, p99, and p99.9 latency distributions
- Hot-path allocation verification
- Compiler, operating-system, and hardware metadata
- Raw result files and summarized comparison tables

Workload generation, console output, and file I/O must remain outside timed regions unless a benchmark explicitly measures them.
