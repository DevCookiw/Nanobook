#include "reference_order_book.hpp"
#include "types.hpp"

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

std::optional<Order> ReferenceOrderBook::find_order(OrderId id) const {
    auto found = orders_.find(id);

    if (found == orders_.end()) {
        return std::nullopt;
    }

    return *(found->second.iterator);
}

std::vector<Trade> ReferenceOrderBook::add_limit(Order incoming) {
    std::vector<Trade> trades;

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
               incoming.quantity
               ,resting.quantity
            );

            trades.push_back(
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
                const OrderId resting_id = resting.id;

                orders_.erase(resting_id);

                queue.pop_front();

                if (queue.empty()) {
                    asks_.erase(best_level);
                }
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

            trades.push_back(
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
                const OrderId resting_id = resting.id;

                orders_.erase(resting_id);

                queue.pop_front();

                if (queue.empty()) {
                     bids_.erase(best_level);
                }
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
        }
    }

    return trades;
}

}
