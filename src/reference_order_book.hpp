#pragma once

#include "types.hpp"
#include <functional>
#include <list>
#include <map>
#include <optional>
#include <unordered_map>
#include <vector>

namespace nanobook{
    class ReferenceOrderBook {
        public:
            ReferenceOrderBook() = default;

            ReferenceOrderBook(const ReferenceOrderBook&) = delete;
            ReferenceOrderBook& operator=(const ReferenceOrderBook&) = delete;

            ReferenceOrderBook(ReferenceOrderBook&&) = delete;
            ReferenceOrderBook& operator=(ReferenceOrderBook&&) = delete;

            std::vector<Trade> add_limit(Order incoming);
            std::optional<Order> find_order(OrderId id) const;
            std::optional<Price> best_bid() const;
            std::optional<Price> best_ask() const;
            [[nodiscard]] bool cancel(OrderId id);
            [[nodiscard]]
            std::optional<std::vector<Trade>> modify(
                OrderId id,
                Price new_price,
                Quantity new_quantity
            );
            [[nodiscard]]
            std::optional<std::vector<Trade>> add_market(
                OrderId id,
                Side side,
                Quantity quantity
            );


        private:
            using OrderQueue = std::list<Order>;
            using BidLevels = std::map<Price, OrderQueue, std::greater<Price>>;
            using AskLevels = std::map<Price, OrderQueue, std::less<Price>>;

            struct OrderLocation{
                Side side;
                Price price;
                OrderQueue::iterator iterator;
            };
            BidLevels bids_;
            AskLevels asks_;
            std::unordered_map<OrderId, OrderLocation> orders_;
    };
}
