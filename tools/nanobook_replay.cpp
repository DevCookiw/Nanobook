#include "nanobook/command_file.hpp"
#include "nanobook/replay.hpp"

#include <filesystem>
#include <iostream>
#include <string_view>
#include <variant>
#include <vector>

namespace {

std::vector<nanobook::Command> make_demo_commands() {
    return {nanobook::LimitCommand{nanobook::Order{1, nanobook::Side::Sell, 101, 5}},
            nanobook::LimitCommand{nanobook::Order{2, nanobook::Side::Sell, 101, 4}},
            nanobook::LimitCommand{nanobook::Order{3, nanobook::Side::Buy, 102, 7}},
            nanobook::CancelCommand{2}};
}

void print_usage(const char* program) {
    std::cerr << "Usage:\n"
              << "  " << program << " <command-file>\n"
              << "  " << program << " --write-demo <command-file>\n";
}

void print_price(const char* label, std::optional<nanobook::Price> price) {
    std::cout << label;
    if (price.has_value()) {
        std::cout << price.value();
    } else {
        std::cout << "none";
    }
    std::cout << '\n';
}

} // namespace

int main(int argc, char** argv) {
    if (argc == 3 && std::string_view{argv[1]} == "--write-demo") {
        const std::filesystem::path output_path = argv[2];
        const auto commands = make_demo_commands();

        if (!nanobook::write_command_file(output_path, commands)) {
            std::cerr << "Failed to write command file: " << output_path << '\n';
            return 1;
        }

        std::cout << "Wrote " << commands.size() << " commands to " << output_path << '\n';
        return 0;
    }

    if (argc != 2) {
        print_usage(argv[0]);
        return 2;
    }

    const std::filesystem::path input_path = argv[1];
    const auto commands = nanobook::read_command_file(input_path);

    if (!commands.has_value()) {
        std::cerr << "Failed to decode command file: " << input_path << '\n';
        return 1;
    }

    nanobook::ReferenceOrderBook book;
    const auto results = nanobook::replay_commands(book, commands.value());

    std::size_t rejected = 0;
    std::size_t trades = 0;
    std::size_t updates = 0;

    for (const nanobook::CommandResult& result : results) {
        if (result.status != nanobook::CommandStatus::Accepted) {
            ++rejected;
        }

        for (const nanobook::Event& event : result.events) {
            if (std::holds_alternative<nanobook::Trade>(event)) {
                ++trades;
            } else {
                ++updates;
            }
        }
    }

    const nanobook::BookSnapshot snapshot = book.snapshot();

    std::cout << "Replay complete\n";
    std::cout << "commands: " << results.size() << '\n';
    std::cout << "rejected: " << rejected << '\n';
    std::cout << "trades: " << trades << '\n';
    std::cout << "book updates: " << updates << '\n';
    std::cout << "active bids: " << snapshot.bids.size() << '\n';
    std::cout << "active asks: " << snapshot.asks.size() << '\n';
    print_price("best bid: ", book.best_bid());
    print_price("best ask: ", book.best_ask());

    return 0;
}
