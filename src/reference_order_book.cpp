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

bool ReferenceOrderBook::cancel(OrderId id) {
    auto found = orders_.find(id);

    if (found == orders_.end()) {
        return false;
    }

    const OrderLocation location = found->second;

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
    return true;
}

std::optional<std::vector<Trade>>
ReferenceOrderBook::modify(
    OrderId id,
    Price new_price,
    Quantity new_quantity
) {
    auto found = orders_.find(id);

    if (found == orders_.end()){
        return std::nullopt;
    }

    if (new_quantity == 0){
        return std::nullopt;
    }

    if (new_price <= 0){
        return std::nullopt;
    }

    const Side saved_side = found->second.iterator->side;

    const bool was_cancelled = cancel(id);

    if (!was_cancelled) {
        return std::nullopt;
    }

    Order replacement{
        id,
        saved_side,
        new_price,
        new_quantity
    };

    auto trades = add_limit(replacement);

    std::optional<std::vector<Trade>> result{
        trades
    };

    return result;
}

std::optional<std::vector<Trade>>
    ReferenceOrderBook::add_market(
        OrderId id,
        Side side,
        Quantity quantity
    ){
        if (quantity == 0) {
            return std::nullopt;
        }

        if (orders_.find(id) != orders_.end()) {
            return std::nullopt;
        }

        std::vector<Trade> trades;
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

                trades.push_back(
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
                    const OrderId resting_id = resting.id;

                    orders_.erase(resting_id);
                    queue.pop_front();

                    if (queue.empty()) {
                        asks_.erase(best_level);
                    }
                }
            }
        }else{
            while (remaining > 0 && !bids_.empty()){
                auto best_level = bids_.begin();
                auto& queue = best_level->second;
                Order& resting = queue.front();

                const Quantity traded_quantity = std::min(
                    remaining,
                    resting.quantity
                );

                trades.push_back(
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
                    const OrderId resting_id = resting.id;

                    orders_.erase(resting_id);
                    queue.pop_front();

                    if (queue.empty()) {
                        bids_.erase(best_level);
                    }
                }
            }
        }
        return std::optional<std::vector<Trade>>{
            trades
        };
    }
}
