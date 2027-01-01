#include "types.hpp"
#include <cassert>
#include <iostream>
#include "reference_order_book.hpp"

int main(){

    nanobook::ReferenceOrderBook matching_book;

    matching_book.add_limit(
        nanobook::Order{1, nanobook::Side::Sell, 101, 5}
    );

    matching_book.add_limit(
        nanobook::Order{2, nanobook::Side::Sell, 101, 4}
    );

    auto trades = matching_book.add_limit(
        nanobook::Order{3, nanobook::Side::Buy, 102, 7}
    );

    assert(trades.status == nanobook::CommandStatus::Accepted);
    assert(trades.events.size() == 2);

    const auto& first_trade = std::get<nanobook::Trade>(trades.events.at(0));
    assert(first_trade.resting_order_id == 1);
    assert(first_trade.incoming_order_id == 3);
    assert(first_trade.price == 101);
    assert(first_trade.quantity == 5);

    const auto& second_trade = std::get<nanobook::Trade>(trades.events.at(1));
    assert(second_trade.resting_order_id == 2);
    assert(second_trade.incoming_order_id == 3);
    assert(second_trade.price == 101);
    assert(second_trade.quantity == 2);


    assert(!matching_book.find_order(1).has_value());
    assert(!matching_book.find_order(3).has_value());

    auto remaining = matching_book.find_order(2);

    assert(remaining.has_value());
    assert(remaining->quantity == 2);

    assert(!matching_book.best_bid().has_value());

    assert(matching_book.best_ask().has_value());
    assert(matching_book.best_ask().value() == 101);

    std::cout<<"NanoBook\n";
    return 0;
}
