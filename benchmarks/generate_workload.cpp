// Builds a seeded, stateful command file. The reference book is used as an oracle so that
// every cancel/modify targets an order that is really resting. Nothing here is timed.
#include "nanobook/command_file.hpp"
#include "nanobook/replay.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <random>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

using namespace nanobook;

int main(int argc, char** argv) {
    if (argc != 5) {
        std::cerr << "usage: " << argv[0] << " <out-file> <seed> <prefill> <measured>\n";
        return 2;
    }
    const std::uint64_t seed = std::stoull(argv[2]);
    const std::size_t prefill = std::stoull(argv[3]);
    const std::size_t measured = std::stoull(argv[4]);

    // mt19937_64 output is fixed by the standard; std::*_distribution is not, so avoid those.
    std::mt19937_64 rng(seed);
    auto below = [&](std::uint64_t n) { return rng() % n; };

    ReferenceOrderBook book;
    std::vector<Command> commands;
    commands.reserve(prefill + measured);

    std::vector<OrderId> live;
    std::unordered_map<OrderId, std::size_t> slot;
    OrderId next_id = 1;
    Price mid = 10'000;
    std::size_t peak_live = 0, rejected = 0, trades = 0;
    std::size_t kinds[4] = {};
    Price lowest = mid, highest = mid;

    auto quantity = [&] { return static_cast<Quantity>(1 + below(100)); };
    auto passive_price = [&](Side side) {
        // Min of two draws: most orders land near the touch, a few land deep.
        const Price offset = static_cast<Price>(1 + std::min(below(200), below(200)));
        return side == Side::Buy ? mid - offset : mid + offset;
    };
    auto new_limit = [&] {
        const Side side = below(2) ? Side::Buy : Side::Sell;
        return Command{LimitCommand{Order{next_id++, side, passive_price(side), quantity()}}};
    };
    auto apply = [&](const Command& command) {
        const CommandResult result = process_command(book, command);
        if (result.status != CommandStatus::Accepted) ++rejected;
        for (const Event& event : result.events) {
            if (std::holds_alternative<Trade>(event)) {
                ++trades;
                continue;
            }
            const auto& update = std::get<BookUpdate>(event);
            if (update.type == BookUpdateType::Added) {
                slot[update.order_id] = live.size();
                live.push_back(update.order_id);
                lowest = std::min(lowest, update.price);
                highest = std::max(highest, update.price);
            } else if (update.type == BookUpdateType::Removed) {
                const std::size_t index = slot.at(update.order_id);
                live[index] = live.back();
                slot[live[index]] = index;
                live.pop_back();
                slot.erase(update.order_id);
            }
        }
        peak_live = std::max(peak_live, live.size());
        commands.push_back(command);
    };

    while (live.size() < prefill) apply(new_limit());
    const std::size_t warmup = commands.size();
    trades = 0;
    std::size_t lowest_live = live.size();
    // A deep book needs a slower-moving mid, or stale orders are swept faster than they are replaced.
    const std::uint64_t mid_step_odds = std::max<std::uint64_t>(100, prefill / 100);

    for (std::size_t i = 0; i < measured; ++i) {
        if (below(mid_step_odds) == 0) {
            mid = std::clamp<Price>(mid + (below(2) ? 1 : -1), 9'000, 11'000);
        }
        // Nudge the mix so that depth hovers around the prefill size.
        const std::uint64_t add = live.size() > prefill ? 35 : 55;
        const std::uint64_t cancel = 89 - add;
        const std::uint64_t roll = below(100);

        if (live.empty() || roll < add) {
            ++kinds[0];
            apply(new_limit());
        } else if (roll < add + cancel) {
            ++kinds[1];
            apply(CancelCommand{live[below(live.size())]});
        } else if (roll < 95) {
            ++kinds[2];
            const OrderId id = live[below(live.size())];
            const Side side = book.find_order(id)->side;
            apply(ModifyCommand{id, passive_price(side), quantity()});
        } else {
            ++kinds[3];
            const Side side = below(2) ? Side::Buy : Side::Sell;
            apply(MarketCommand{next_id++, side, quantity()});
        }
        lowest_live = std::min(lowest_live, live.size());
    }

    if (!write_command_file(argv[1], commands)) {
        std::cerr << "write failed\n";
        return 1;
    }

    const auto snapshot = book.snapshot();
    std::set<Price> levels;
    for (const auto& order : snapshot.bids) levels.insert(order.price);
    for (const auto& order : snapshot.asks) levels.insert(order.price);

    std::cout << "seed=" << seed << " warmup_commands=" << warmup << " measured=" << measured
              << "\nlimit=" << kinds[0] << " cancel=" << kinds[1] << " modify=" << kinds[2]
              << " market=" << kinds[3] << "\ntrades=" << trades << " rejected=" << rejected
              << "\nlowest_active_orders=" << lowest_live << " peak_active_orders=" << peak_live << " final_active_orders=" << live.size()
              << " final_price_levels=" << levels.size() << "\nprice_range=" << lowest << ".."
              << highest << "\n";
    return rejected == 0 ? 0 : 1;
}
