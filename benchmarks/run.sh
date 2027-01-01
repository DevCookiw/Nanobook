#!/bin/sh
# Usage: sh benchmarks/run.sh   (from the repository root). Raw output lands in build/results/.
set -eu
commands=${COMMANDS:-1000000}
cmake -S . -B build/release -DCMAKE_BUILD_TYPE=Release
cmake --build build/release --parallel
ctest --test-dir build/release --output-on-failure
mkdir -p build/results
stamp=$(date +%Y%m%d-%H%M%S)
out=build/results/reference-$stamp.txt
{ git rev-parse HEAD; git status --short; uname -a; } > "$out"
for depth in 1000 10000 100000; do
    file=build/results/workload-$depth.nbkc
    echo "== depth $depth" >> "$out"
    build/release/benchmarks/generate_workload "$file" 42 "$depth" "$commands" >> "$out"
    # Every prefill command is a resting limit order, so warm-up count equals depth.
    build/release/benchmarks/bench_reference "$file" "$depth" 7 >> "$out"
done
cat "$out"
echo "saved to $out"
