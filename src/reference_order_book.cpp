#include "nanobook/reference_order_book.hpp"

#include <algorithm>

namespace nanobook {

std::optional<Price> ReferenceOrderBook::best_bid() const {
    if (bids_.empty()) {
        return std::nullopt;
    }

    return bids_.begin()->first;
}

std::optional<Price> ReferenceOrderBook::best_ask() const {
    if (asks_.empty()) {
        return std::nullopt;
    }

    return asks_.begin()->first;
}

BookSnapshot ReferenceOrderBook::snapshot() const {
    BookSnapshot result;

    for (const auto& [price, queue] : bids_) {
        (void)price;
        for (const Order& order : queue) {
            result.bids.push_back(order);
        }
    }

    for (const auto& [price, queue] : asks_) {
        (void)price;
        for (const Order& order : queue) {
            result.asks.push_back(order);
        }
    }

    return result;
}

std::optional<Order> ReferenceOrderBook::find_order(OrderId id) const {
    auto found = orders_.find(id);

    if (found == orders_.end()) {
        return std::nullopt;
    }

    return *(found->second.iterator);
}

CommandResult ReferenceOrderBook::add_limit(Order incoming) {
    if (incoming.quantity == 0) {
        return CommandResult{CommandStatus::InvalidQuantity, {}};
    }

    if (incoming.price <= 0) {
        return CommandResult{CommandStatus::InvalidPrice, {}};
    }

    if (orders_.find(incoming.id) != orders_.end()) {
        return CommandResult{CommandStatus::DuplicateOrderId, {}};
    }

    std::vector<Event> events;

    if (incoming.side == Side::Buy) {
        while (
            incoming.quantity > 0 &&
            !asks_.empty() &&
            incoming.price >= asks_.begin()->first
        ) {
            auto best_level = asks_.begin();
            auto& queue = best_level->second;
            Order& resting = queue.front();

            const Quantity traded_quantity = std::min(
                incoming.quantity,
                resting.quantity
            );

            events.push_back(
                Trade{
                    resting.id,
                    incoming.id,
                    resting.price,
                    traded_quantity
                }
            );

            incoming.quantity -= traded_quantity;
            resting.quantity -= traded_quantity;

            if (resting.quantity == 0) {
                events.push_back(BookUpdate{
                    BookUpdateType::Removed,
                    resting.id,
                    resting.side,
                    resting.price,
                    0
                });

                const OrderId resting_id = resting.id;
                orders_.erase(resting_id);
                queue.pop_front();

                if (queue.empty()) {
                    asks_.erase(best_level);
                }
            } else {
                events.push_back(BookUpdate{
                    BookUpdateType::Reduced,
                    resting.id,
                    resting.side,
                    resting.price,
                    resting.quantity
                });
            }
        }

        if (incoming.quantity > 0) {
            auto& queue = bids_[incoming.price];

            auto order_iterator =
                queue.insert(queue.end(), incoming);

            orders_.emplace(
                incoming.id,
                OrderLocation{
                    incoming.side,
                    incoming.price,
                    order_iterator
                }
            );

            events.push_back(BookUpdate{
                BookUpdateType::Added,
                incoming.id,
                incoming.side,
                incoming.price,
                incoming.quantity
            });
        }
    } else {

        while(
            incoming.quantity > 0 &&
            !bids_.empty() &&
            incoming.price <= bids_.begin()->first
        ){
            auto best_level = bids_.begin();
            auto& queue = best_level->second;
            Order& resting = queue.front();

            const Quantity traded_quantity = std::min(
                incoming.quantity,
                resting.quantity
            );

            events.push_back(
                Trade{
                    resting.id,
                    incoming.id,
                    resting.price,
                    traded_quantity
                }
            );

            incoming.quantity -= traded_quantity;
            resting.quantity -= traded_quantity;

            if (resting.quantity == 0) {
                events.push_back(BookUpdate{
                    BookUpdateType::Removed,
                    resting.id,
                    resting.side,
                    resting.price,
                    0
                });

                const OrderId resting_id = resting.id;
                orders_.erase(resting_id);
                queue.pop_front();

                if (queue.empty()) {
                    bids_.erase(best_level);
                }
            } else {
                events.push_back(BookUpdate{
                    BookUpdateType::Reduced,
                    resting.id,
                    resting.side,
                    resting.price,
                    resting.quantity
                });
            }
        }
        if (incoming.quantity > 0) {
            auto& queue = asks_[incoming.price];

            auto order_iterator = queue.insert(queue.end(), incoming);

            orders_.emplace(
                incoming.id,
                OrderLocation{
                    incoming.side,
                    incoming.price,
                    order_iterator
                }
            );

            events.push_back(BookUpdate{
                BookUpdateType::Added,
                incoming.id,
                incoming.side,
                incoming.price,
                incoming.quantity
            });
        }
    }

    return CommandResult{
        CommandStatus::Accepted,
        events
    };
}


CommandResult ReferenceOrderBook::cancel(OrderId id){
    auto found = orders_.find(id);

    if (found == orders_.end()) {
        return CommandResult{
            CommandStatus::UnknownOrderId,
            {}
        };
    }

    const OrderLocation location = found->second;
    const Order& order = *location.iterator;
    std::vector<Event> events;

    events.push_back(BookUpdate{
        BookUpdateType::Removed,
        order.id,
        order.side,
        order.price,
        0
    });

    if (location.side == Side::Buy) {
        auto level = bids_.find(location.price);

        level->second.erase(location.iterator);

        if (level->second.empty()) {
            bids_.erase(level);
        }
    } else {
        auto level = asks_.find(location.price);

        level->second.erase(location.iterator);

        if (level->second.empty()) {
            asks_.erase(level);
        }
    }

    orders_.erase(found);
    return CommandResult{
        CommandStatus::Accepted,
        events
    };
}

CommandResult ReferenceOrderBook::modify(
    OrderId id,
    Price new_price,
    Quantity new_quantity
) {
    auto found = orders_.find(id);

    if (found == orders_.end()) {
        return CommandResult{CommandStatus::UnknownOrderId, {}};
    }

    if (new_quantity == 0) {
        return CommandResult{CommandStatus::InvalidQuantity, {}};
    }

    if (new_price <= 0) {
        return CommandResult{CommandStatus::InvalidPrice, {}};
    }

    const Side saved_side = found->second.iterator->side;
    CommandResult result = cancel(id);

    if (result.status != CommandStatus::Accepted) {
        return result;
    }

    const Order replacement{
        id,
        saved_side,
        new_price,
        new_quantity
    };

    CommandResult replacement_result = add_limit(replacement);
    result.status = replacement_result.status;
    result.events.insert(
        result.events.end(),
        replacement_result.events.begin(),
        replacement_result.events.end()
    );

    return result;
}

CommandResult
ReferenceOrderBook::add_market(
        OrderId id,
        Side side,
        Quantity quantity
    ){
        if (quantity == 0) {
            return CommandResult{
                CommandStatus::InvalidQuantity,
                {}
            };
        }

        if (orders_.find(id) != orders_.end()) {
            return CommandResult{
                CommandStatus::DuplicateOrderId,
                {}
            };
        }

        std::vector<Event> events;
        Quantity remaining = quantity;

        if (side == Side::Buy) {
            while (remaining > 0 && !asks_.empty()) {
                auto best_level = asks_.begin();
                auto& queue = best_level->second;
                Order& resting = queue.front();

                const Quantity traded_quantity = std::min(
                    remaining,
                    resting.quantity
                );

                events.push_back(
                    Trade{
                        resting.id,
                        id,
                        resting.price,
                        traded_quantity
                    }
                );

                remaining -= traded_quantity;
                resting.quantity -= traded_quantity;

                if (resting.quantity == 0) {
                    events.push_back(BookUpdate{
                        BookUpdateType::Removed,
                        resting.id,
                        resting.side,
                        resting.price,
                        0
                    });

                    const OrderId resting_id = resting.id;
                    orders_.erase(resting_id);
                    queue.pop_front();

                    if (queue.empty()) {
                        asks_.erase(best_level);
                    }
                } else {
                    events.push_back(BookUpdate{
                        BookUpdateType::Reduced,
                        resting.id,
                        resting.side,
                        resting.price,
                        resting.quantity
                    });
                }
            }
        } else {
            while (remaining > 0 && !bids_.empty()){
                auto best_level = bids_.begin();
                auto& queue = best_level->second;
                Order& resting = queue.front();

                const Quantity traded_quantity = std::min(
                    remaining,
                    resting.quantity
                );

                events.push_back(
                    Trade{
                        resting.id,
                        id,
                        resting.price,
                        traded_quantity
                    }
                );

                remaining -= traded_quantity;
                resting.quantity -= traded_quantity;

                if (resting.quantity == 0) {
                    events.push_back(BookUpdate{
                        BookUpdateType::Removed,
                        resting.id,
                        resting.side,
                        resting.price,
                        0
                    });

                    const OrderId resting_id = resting.id;
                    orders_.erase(resting_id);
                    queue.pop_front();

                    if (queue.empty()) {
                        bids_.erase(best_level);
                    }
                } else {
                    events.push_back(BookUpdate{
                        BookUpdateType::Reduced,
                        resting.id,
                        resting.side,
                        resting.price,
                        resting.quantity
                    });
                }
            }
        }
        return CommandResult{
            CommandStatus::Accepted,
            events
        };
    }
}
