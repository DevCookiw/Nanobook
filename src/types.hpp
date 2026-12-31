#pragma once
#include <cstdint>

namespace nanobook{
    using OrderId = std::uint64_t;
    using Price = std::int64_t;
    using Quantity = std::uint32_t;

    enum class Side {
        Buy,
        Sell
    };

    struct Order {
        OrderId id;
        Side side;
        Price price;
        Quantity quantity;
    };
    struct Trade {
        OrderId resting_order_id;
        OrderId incoming_order_id;
        Price price;
        Quantity quantity;
    };
}
