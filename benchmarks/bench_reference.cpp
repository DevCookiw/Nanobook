// Replays a pre-generated command file and reports throughput, latency and allocations.
// Timed region: process_command only. File I/O, decoding and warm-up are outside it.
#include "nanobook/command_file.hpp"
#include "nanobook/replay.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <string>
#include <variant>
#include <vector>

// Counts every ordinary heap allocation in this binary (single-threaded).
static std::uint64_t g_allocations = 0;
static std::uint64_t g_allocated_bytes = 0;

void* operator new(std::size_t size) {
    ++g_allocations;
    g_allocated_bytes += size;
    if (void* p = std::malloc(size ? size : 1)) return p;
    throw std::bad_alloc{};
}
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }

using namespace nanobook;
using Clock = std::chrono::steady_clock;

static std::uint64_t nanos(Clock::duration d) {
    return static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(d).count());
}

// Fixed-size histogram with 1 ns buckets, so memory does not grow with the number of commands.
// Samples of 100 us or more share the last bucket; the true maximum is kept separately.
struct Histogram {
    std::vector<std::uint64_t> buckets = std::vector<std::uint64_t>(100'001);
    std::uint64_t count = 0;
    std::uint64_t max = 0;

    void add(std::uint64_t ns) {
        ++buckets[std::min<std::uint64_t>(ns, buckets.size() - 1)];
        ++count;
        max = std::max(max, ns);
    }

    // Nearest-rank percentile.
    std::uint64_t percentile(double p) const {
        if (count == 0) return 0;
        const auto rank =
            std::min(static_cast<std::uint64_t>(p / 100.0 * static_cast<double>(count)), count - 1);
        std::uint64_t seen = 0;
        for (std::size_t ns = 0; ns < buckets.size(); ++ns) {
            seen += buckets[ns];
            if (seen > rank) return ns;
        }
        return max;
    }
};

static void report(const char* label, const Histogram& h) {
    std::printf("  %-7s n=%-9llu p50=%-6llu p90=%-6llu p99=%-6llu p99.9=%-6llu max=%llu\n", label,
                (unsigned long long)h.count, (unsigned long long)h.percentile(50),
                (unsigned long long)h.percentile(90), (unsigned long long)h.percentile(99),
                (unsigned long long)h.percentile(99.9), (unsigned long long)h.max);
}

int main(int argc, char** argv) {
    if (argc < 3 || argc > 4) {
        std::fprintf(stderr, "usage: %s <command-file> <warmup-commands> [runs]\n", argv[0]);
        return 2;
    }
#ifndef NDEBUG
    std::fprintf(stderr, "WARNING: not a Release build; these numbers are meaningless.\n");
#endif
    const auto loaded = read_command_file(argv[1]);
    const std::size_t warmup = std::stoull(argv[2]);
    const int runs = argc == 4 ? std::stoi(argv[3]) : 5;
    if (!loaded || warmup >= loaded->size() || runs < 1) {
        std::fprintf(stderr, "bad command file, warm-up count or run count\n");
        return 1;
    }
    const std::vector<Command>& commands = *loaded;
    const std::size_t measured = commands.size() - warmup;

    Histogram timer;
    for (int i = 0; i < 1'000'000; ++i) {
        const auto a = Clock::now();
        const auto b = Clock::now();
        timer.add(nanos(b - a));
    }
    std::printf("compiler: %s\ncommands: %zu warm-up + %zu measured, %d runs\n", __VERSION__,
                warmup, measured, runs);
    std::printf("timer overhead (ns), included in every latency sample:\n");
    report("timer", timer);

    std::uint64_t checksum = 0; // uses the results so the work cannot be optimised away
    Histogram all, by_type[4];
    std::vector<double> rates;

    // Run 0 warms the process (page cache, allocator arenas) and is discarded.
    for (int run = 0; run <= runs; ++run) {
        { // Throughput: one clock pair around the whole batch.
            ReferenceOrderBook book;
            for (std::size_t i = 0; i < warmup; ++i) process_command(book, commands[i]);
            const auto allocs = g_allocations;
            const auto bytes = g_allocated_bytes;
            const auto start = Clock::now();
            for (std::size_t i = warmup; i < commands.size(); ++i) {
                checksum += process_command(book, commands[i]).events.size();
            }
            const auto elapsed = nanos(Clock::now() - start);
            const double rate = static_cast<double>(measured) * 1e3 / static_cast<double>(elapsed);
            if (run > 0) {
                rates.push_back(rate);
                std::printf("run %d: %.2f M cmds/s, %.2f allocs/cmd, %.1f bytes/cmd\n", run, rate,
                            static_cast<double>(g_allocations - allocs) / measured,
                            static_cast<double>(g_allocated_bytes - bytes) / measured);
            }
        }
        { // Latency: separate pass on a fresh book, one clock pair per command.
            ReferenceOrderBook book;
            for (std::size_t i = 0; i < warmup; ++i) process_command(book, commands[i]);
            for (std::size_t i = warmup; i < commands.size(); ++i) {
                const auto a = Clock::now();
                const CommandResult result = process_command(book, commands[i]);
                const auto b = Clock::now();
                checksum += result.events.size();
                if (run > 0) {
                    all.add(nanos(b - a));
                    by_type[commands[i].index()].add(nanos(b - a));
                }
            }
        }
    }

    std::sort(rates.begin(), rates.end());
    std::printf("throughput median: %.2f M cmds/s (min %.2f, max %.2f)\n", rates[rates.size() / 2],
                rates.front(), rates.back());
    std::printf("latency (ns), all runs pooled:\n");
    report("all", all);
    const char* names[] = {"limit", "market", "cancel", "modify"};
    for (int i = 0; i < 4; ++i) report(names[i], by_type[i]);
    std::printf("checksum: %llu\n", (unsigned long long)checksum);
}
