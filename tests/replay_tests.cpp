#include "nanobook/command_codec.hpp"
#include "nanobook/command_file.hpp"
#include "nanobook/replay.hpp"

#include <cassert>
#include <cstdint>
#include <filesystem>
#include <iostream>
#include <system_error>
#include <vector>

namespace {

std::vector<nanobook::Command> make_commands() {
    return {nanobook::LimitCommand{nanobook::Order{1, nanobook::Side::Sell, 101, 5}},
            nanobook::LimitCommand{nanobook::Order{2, nanobook::Side::Sell, 101, 4}},
            nanobook::LimitCommand{nanobook::Order{3, nanobook::Side::Buy, 102, 7}},
            nanobook::ModifyCommand{2, 102, 3},
            nanobook::CancelCommand{2},
            nanobook::MarketCommand{4, nanobook::Side::Buy, 1},
            nanobook::CancelCommand{999},
            nanobook::LimitCommand{nanobook::Order{5, nanobook::Side::Buy, 100, 0}},
            nanobook::LimitCommand{nanobook::Order{6, nanobook::Side::Buy, 99, 2}},
            nanobook::MarketCommand{7, nanobook::Side::Sell, 1}};
}

void test_replay_is_deterministic() {
    const auto commands = make_commands();

    nanobook::ReferenceOrderBook first_book;
    nanobook::ReferenceOrderBook second_book;

    const auto first_results = nanobook::replay_commands(first_book, commands);
    const auto second_results = nanobook::replay_commands(second_book, commands);

    assert(first_results == second_results);
    assert(first_book.snapshot() == second_book.snapshot());
    assert(first_book.best_bid() == second_book.best_bid());
    assert(first_book.best_ask() == second_book.best_ask());

    assert(first_results.size() == commands.size());
    assert(first_results[0].status == nanobook::CommandStatus::Accepted);
    assert(first_results[3].status == nanobook::CommandStatus::Accepted);
    assert(first_results[6].status == nanobook::CommandStatus::UnknownOrderId);
    assert(first_results[7].status == nanobook::CommandStatus::InvalidQuantity);

    const auto snapshot = first_book.snapshot();
    assert(snapshot.bids.size() == 1);
    assert(snapshot.asks.empty());
    assert((snapshot.bids[0] == nanobook::Order{6, nanobook::Side::Buy, 99, 1}));
}

void test_binary_round_trip() {
    const auto commands = make_commands();
    const auto bytes = nanobook::encode_commands(commands);
    const auto decoded = nanobook::decode_commands(bytes);

    assert(decoded.has_value());
    assert(decoded.value() == commands);

    nanobook::ReferenceOrderBook original_book;
    nanobook::ReferenceOrderBook decoded_book;

    const auto original_results = nanobook::replay_commands(original_book, commands);
    const auto decoded_results = nanobook::replay_commands(decoded_book, decoded.value());

    assert(original_results == decoded_results);
    assert(original_book.snapshot() == decoded_book.snapshot());
}

void test_binary_file_round_trip() {
    const auto commands = make_commands();
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() / "nanobook_commands_test.nbkc";

    std::error_code error;
    std::filesystem::remove(path, error);

    assert(nanobook::write_command_file(path, commands));

    const auto decoded = nanobook::read_command_file(path);
    assert(decoded.has_value());
    assert(decoded.value() == commands);

    std::filesystem::remove(path, error);
    assert(!nanobook::read_command_file(path).has_value());
}

void test_binary_decoder_rejects_invalid_input() {
    const auto commands = make_commands();
    const auto valid_bytes = nanobook::encode_commands(commands);

    auto bad_magic = valid_bytes;
    bad_magic[0] = 0;
    assert(!nanobook::decode_commands(bad_magic).has_value());

    auto bad_version = valid_bytes;
    bad_version[4] = 2;
    assert(!nanobook::decode_commands(bad_version).has_value());

    auto bad_command_type = valid_bytes;
    bad_command_type[14] = 255;
    assert(!nanobook::decode_commands(bad_command_type).has_value());

    auto truncated = valid_bytes;
    truncated.pop_back();
    assert(!nanobook::decode_commands(truncated).has_value());

    auto trailing_data = valid_bytes;
    trailing_data.push_back(0);
    assert(!nanobook::decode_commands(trailing_data).has_value());

    const std::vector<std::uint8_t> empty;
    assert(!nanobook::decode_commands(empty).has_value());
}

} // namespace

int main() {
    test_replay_is_deterministic();
    test_binary_round_trip();
    test_binary_file_round_trip();
    test_binary_decoder_rejects_invalid_input();

    std::cout << "All NanoBook replay tests passed\n";
    return 0;
}
