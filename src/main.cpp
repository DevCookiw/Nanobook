#include "reference_order_book.hpp"
#include "types.hpp"

#include <cassert>
#include <iostream>

namespace {

void test_buy_matches_fifo_asks() {
    nanobook::ReferenceOrderBook book;

    const auto first_ask_trades = book.add_limit(
        nanobook::Order{1, nanobook::Side::Sell, 101, 5}
    );
    const auto second_ask_trades = book.add_limit(
        nanobook::Order{2, nanobook::Side::Sell, 101, 4}
    );
    const auto trades = book.add_limit(
        nanobook::Order{3, nanobook::Side::Buy, 102, 7}
    );

    assert(first_ask_trades.empty());
    assert(second_ask_trades.empty());
    assert(trades.size() == 2);

    assert(trades[0].resting_order_id == 1);
    assert(trades[0].incoming_order_id == 3);
    assert(trades[0].price == 101);
    assert(trades[0].quantity == 5);

    assert(trades[1].resting_order_id == 2);
    assert(trades[1].incoming_order_id == 3);
    assert(trades[1].price == 101);
    assert(trades[1].quantity == 2);

    assert(!book.find_order(1).has_value());
    assert(!book.find_order(3).has_value());

    const auto remaining_ask = book.find_order(2);
    assert(remaining_ask.has_value());
    assert(remaining_ask->quantity == 2);

    assert(!book.best_bid().has_value());
    assert(book.best_ask().has_value());
    assert(book.best_ask().value() == 101);
}

void test_sell_matches_fifo_bids() {
    nanobook::ReferenceOrderBook book;

    const auto first_bid_trades = book.add_limit(
        nanobook::Order{20, nanobook::Side::Buy, 100, 5}
    );
    const auto second_bid_trades = book.add_limit(
        nanobook::Order{21, nanobook::Side::Buy, 100, 4}
    );
    const auto trades = book.add_limit(
        nanobook::Order{22, nanobook::Side::Sell, 99, 7}
    );

    assert(first_bid_trades.empty());
    assert(second_bid_trades.empty());
    assert(trades.size() == 2);

    assert(trades[0].resting_order_id == 20);
    assert(trades[0].incoming_order_id == 22);
    assert(trades[0].price == 100);
    assert(trades[0].quantity == 5);

    assert(trades[1].resting_order_id == 21);
    assert(trades[1].incoming_order_id == 22);
    assert(trades[1].price == 100);
    assert(trades[1].quantity == 2);

    assert(!book.find_order(20).has_value());
    assert(!book.find_order(22).has_value());

    const auto remaining_bid = book.find_order(21);
    assert(remaining_bid.has_value());
    assert(remaining_bid->quantity == 2);

    assert(book.best_bid().has_value());
    assert(book.best_bid().value() == 100);
    assert(!book.best_ask().has_value());
}

} // namespace

int main() {
    test_buy_matches_fifo_asks();
    test_sell_matches_fifo_bids();

    std::cout << "All NanoBook tests passed\n";
    return 0;
}
