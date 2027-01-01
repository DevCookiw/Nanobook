#include "nanobook/reference_order_book.hpp"

#include <cassert>
#include <iostream>

namespace {

void assert_trade(const nanobook::Trade& trade, nanobook::OrderId resting_id,
                  nanobook::OrderId incoming_id, nanobook::Price price,
                  nanobook::Quantity quantity) {
    assert(trade.resting_order_id == resting_id);
    assert(trade.incoming_order_id == incoming_id);
    assert(trade.price == price);
    assert(trade.quantity == quantity);
}

void assert_trade_event(const nanobook::Event& event, nanobook::OrderId resting_id,
                        nanobook::OrderId incoming_id, nanobook::Price price,
                        nanobook::Quantity quantity) {
    assert(std::holds_alternative<nanobook::Trade>(event));
    assert_trade(std::get<nanobook::Trade>(event), resting_id, incoming_id, price, quantity);
}

void assert_book_update_event(const nanobook::Event& event, nanobook::BookUpdateType type,
                              nanobook::OrderId order_id, nanobook::Side side,
                              nanobook::Price price, nanobook::Quantity remaining_quantity) {
    assert(std::holds_alternative<nanobook::BookUpdate>(event));

    const auto& update = std::get<nanobook::BookUpdate>(event);
    assert(update.type == type);
    assert(update.order_id == order_id);
    assert(update.side == side);
    assert(update.price == price);
    assert(update.remaining_quantity == remaining_quantity);
}

void assert_order(const nanobook::ReferenceOrderBook& book, nanobook::OrderId id,
                  nanobook::Side side, nanobook::Price price, nanobook::Quantity quantity) {
    const auto order = book.find_order(id);
    assert(order.has_value());
    assert(order->side == side);
    assert(order->price == price);
    assert(order->quantity == quantity);
}

void test_limit_matching_and_fifo() {
    nanobook::ReferenceOrderBook book;

    book.add_limit(nanobook::Order{1, nanobook::Side::Sell, 101, 5});
    book.add_limit(nanobook::Order{2, nanobook::Side::Sell, 101, 4});

    const auto result = book.add_limit(nanobook::Order{3, nanobook::Side::Buy, 102, 7});

    assert(result.status == nanobook::CommandStatus::Accepted);
    assert(result.events.size() == 4);
    assert_trade_event(result.events[0], 1, 3, 101, 5);
    assert_book_update_event(result.events[1], nanobook::BookUpdateType::Removed, 1,
                             nanobook::Side::Sell, 101, 0);
    assert_trade_event(result.events[2], 2, 3, 101, 2);
    assert_book_update_event(result.events[3], nanobook::BookUpdateType::Reduced, 2,
                             nanobook::Side::Sell, 101, 2);
    assert(!book.find_order(1).has_value());
    assert(!book.find_order(3).has_value());
    assert_order(book, 2, nanobook::Side::Sell, 101, 2);
    assert(book.best_ask().value() == 101);
    assert(!book.best_bid().has_value());
}

void test_limit_matching_across_price_levels() {
    nanobook::ReferenceOrderBook book;

    book.add_limit(nanobook::Order{60, nanobook::Side::Sell, 103, 3});
    book.add_limit(nanobook::Order{61, nanobook::Side::Sell, 101, 4});
    book.add_limit(nanobook::Order{62, nanobook::Side::Sell, 102, 2});

    const auto result = book.add_limit(nanobook::Order{63, nanobook::Side::Buy, 103, 8});

    assert(result.status == nanobook::CommandStatus::Accepted);
    assert(result.events.size() == 6);

    assert_trade_event(result.events[0], 61, 63, 101, 4);
    assert_book_update_event(result.events[1], nanobook::BookUpdateType::Removed, 61,
                             nanobook::Side::Sell, 101, 0);
    assert_trade_event(result.events[2], 62, 63, 102, 2);
    assert_book_update_event(result.events[3], nanobook::BookUpdateType::Removed, 62,
                             nanobook::Side::Sell, 102, 0);
    assert_trade_event(result.events[4], 60, 63, 103, 2);
    assert_book_update_event(result.events[5], nanobook::BookUpdateType::Reduced, 60,
                             nanobook::Side::Sell, 103, 1);

    assert_order(book, 60, nanobook::Side::Sell, 103, 1);
    assert(!book.find_order(61).has_value());
    assert(!book.find_order(62).has_value());
    assert(!book.find_order(63).has_value());
    assert(book.best_ask().value() == 103);
    assert(!book.best_bid().has_value());
}

void test_limit_validation() {
    nanobook::ReferenceOrderBook book;

    const auto zero_quantity = book.add_limit(nanobook::Order{10, nanobook::Side::Buy, 100, 0});
    const auto invalid_price = book.add_limit(nanobook::Order{11, nanobook::Side::Buy, 0, 5});
    assert(zero_quantity.status == nanobook::CommandStatus::InvalidQuantity);
    assert(zero_quantity.events.empty());
    assert(invalid_price.status == nanobook::CommandStatus::InvalidPrice);
    assert(invalid_price.events.empty());

    const auto accepted = book.add_limit(nanobook::Order{12, nanobook::Side::Buy, 100, 5});
    assert(accepted.status == nanobook::CommandStatus::Accepted);
    assert(accepted.events.size() == 1);
    assert_book_update_event(accepted.events[0], nanobook::BookUpdateType::Added, 12,
                             nanobook::Side::Buy, 100, 5);

    const auto duplicate = book.add_limit(nanobook::Order{12, nanobook::Side::Sell, 99, 5});
    assert(duplicate.status == nanobook::CommandStatus::DuplicateOrderId);
    assert(duplicate.events.empty());
    assert_order(book, 12, nanobook::Side::Buy, 100, 5);
}

void test_cancellation() {
    nanobook::ReferenceOrderBook book;

    book.add_limit(nanobook::Order{20, nanobook::Side::Buy, 100, 5});
    book.add_limit(nanobook::Order{21, nanobook::Side::Sell, 101, 4});

    const auto cancel_bid = book.cancel(20);
    const auto cancel_ask = book.cancel(21);
    const auto cancel_unknown = book.cancel(999);

    assert(cancel_bid.status == nanobook::CommandStatus::Accepted);
    assert(cancel_bid.events.size() == 1);
    assert_book_update_event(cancel_bid.events[0], nanobook::BookUpdateType::Removed, 20,
                             nanobook::Side::Buy, 100, 0);
    assert(cancel_ask.status == nanobook::CommandStatus::Accepted);
    assert(cancel_ask.events.size() == 1);
    assert_book_update_event(cancel_ask.events[0], nanobook::BookUpdateType::Removed, 21,
                             nanobook::Side::Sell, 101, 0);
    assert(cancel_unknown.status == nanobook::CommandStatus::UnknownOrderId);
    assert(cancel_unknown.events.empty());
    assert(!book.find_order(20).has_value());
    assert(!book.find_order(21).has_value());
    assert(!book.best_bid().has_value());
    assert(!book.best_ask().has_value());
}

void test_modification_and_priority_loss() {
    nanobook::ReferenceOrderBook book;

    book.add_limit(nanobook::Order{30, nanobook::Side::Buy, 100, 5});
    book.add_limit(nanobook::Order{31, nanobook::Side::Buy, 100, 5});

    const auto modified = book.modify(30, 100, 5);
    assert(modified.status == nanobook::CommandStatus::Accepted);
    assert(modified.events.size() == 2);
    assert_book_update_event(modified.events[0], nanobook::BookUpdateType::Removed, 30,
                             nanobook::Side::Buy, 100, 0);
    assert_book_update_event(modified.events[1], nanobook::BookUpdateType::Added, 30,
                             nanobook::Side::Buy, 100, 5);

    const auto result = book.add_limit(nanobook::Order{32, nanobook::Side::Sell, 100, 5});
    assert(result.status == nanobook::CommandStatus::Accepted);
    assert(result.events.size() == 2);
    assert_trade_event(result.events[0], 31, 32, 100, 5);
    assert_book_update_event(result.events[1], nanobook::BookUpdateType::Removed, 31,
                             nanobook::Side::Buy, 100, 0);
    assert_order(book, 30, nanobook::Side::Buy, 100, 5);

    const auto invalid_modify = book.modify(30, 0, 8);
    assert(invalid_modify.status == nanobook::CommandStatus::InvalidPrice);
    assert(invalid_modify.events.empty());
    assert_order(book, 30, nanobook::Side::Buy, 100, 5);
}

void test_sell_side_book_updates() {
    nanobook::ReferenceOrderBook book;

    book.add_limit(nanobook::Order{50, nanobook::Side::Buy, 100, 5});
    book.add_limit(nanobook::Order{51, nanobook::Side::Buy, 100, 4});

    const auto result = book.add_limit(nanobook::Order{52, nanobook::Side::Sell, 100, 7});

    assert(result.status == nanobook::CommandStatus::Accepted);
    assert(result.events.size() == 4);
    assert_trade_event(result.events[0], 50, 52, 100, 5);
    assert_book_update_event(result.events[1], nanobook::BookUpdateType::Removed, 50,
                             nanobook::Side::Buy, 100, 0);
    assert_trade_event(result.events[2], 51, 52, 100, 2);
    assert_book_update_event(result.events[3], nanobook::BookUpdateType::Reduced, 51,
                             nanobook::Side::Buy, 100, 2);
}

void test_market_orders() {
    nanobook::ReferenceOrderBook book;

    book.add_limit(nanobook::Order{40, nanobook::Side::Sell, 101, 2});
    book.add_limit(nanobook::Order{41, nanobook::Side::Sell, 102, 3});

    const auto buy_result = book.add_market(42, nanobook::Side::Buy, 7);
    assert(buy_result.status == nanobook::CommandStatus::Accepted);
    assert(buy_result.events.size() == 4);
    assert_trade_event(buy_result.events[0], 40, 42, 101, 2);
    assert_book_update_event(buy_result.events[1], nanobook::BookUpdateType::Removed, 40,
                             nanobook::Side::Sell, 101, 0);
    assert_trade_event(buy_result.events[2], 41, 42, 102, 3);
    assert_book_update_event(buy_result.events[3], nanobook::BookUpdateType::Removed, 41,
                             nanobook::Side::Sell, 102, 0);
    assert(!book.find_order(42).has_value());
    assert(!book.best_ask().has_value());

    const auto empty_result = book.add_market(43, nanobook::Side::Sell, 5);
    assert(empty_result.status == nanobook::CommandStatus::Accepted);
    assert(empty_result.events.empty());

    const auto zero_quantity = book.add_market(44, nanobook::Side::Buy, 0);
    assert(zero_quantity.status == nanobook::CommandStatus::InvalidQuantity);
    assert(zero_quantity.events.empty());

    book.add_limit(nanobook::Order{45, nanobook::Side::Sell, 103, 5});
    const auto partial_fill = book.add_market(46, nanobook::Side::Buy, 2);
    assert(partial_fill.status == nanobook::CommandStatus::Accepted);
    assert(partial_fill.events.size() == 2);
    assert_trade_event(partial_fill.events[0], 45, 46, 103, 2);
    assert_book_update_event(partial_fill.events[1], nanobook::BookUpdateType::Reduced, 45,
                             nanobook::Side::Sell, 103, 3);

    const auto duplicate_id = book.add_market(45, nanobook::Side::Sell, 5);
    assert(duplicate_id.status == nanobook::CommandStatus::DuplicateOrderId);
    assert(duplicate_id.events.empty());
    assert_order(book, 45, nanobook::Side::Sell, 103, 3);

    nanobook::ReferenceOrderBook sell_book;
    sell_book.add_limit(nanobook::Order{47, nanobook::Side::Buy, 100, 5});
    const auto sell_result = sell_book.add_market(48, nanobook::Side::Sell, 2);
    assert(sell_result.status == nanobook::CommandStatus::Accepted);
    assert(sell_result.events.size() == 2);
    assert_trade_event(sell_result.events[0], 47, 48, 100, 2);
    assert_book_update_event(sell_result.events[1], nanobook::BookUpdateType::Reduced, 47,
                             nanobook::Side::Buy, 100, 3);
}

} // namespace

int main() {
    test_limit_matching_and_fifo();
    test_limit_matching_across_price_levels();
    test_limit_validation();
    test_cancellation();
    test_modification_and_priority_loss();
    test_sell_side_book_updates();
    test_market_orders();

    std::cout << "All NanoBook regression tests passed\n";
    return 0;
}
