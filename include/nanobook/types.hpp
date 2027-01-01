#pragma once
#include <cstdint>
#include <variant>
#include <vector>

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

        bool operator==(const Order&) const = default;
    };

    struct Trade {
        OrderId resting_order_id;
        OrderId incoming_order_id;
        Price price;
        Quantity quantity;

        bool operator==(const Trade&) const = default;
    };

    enum class BookUpdateType {
        Added,
        Reduced,
        Removed
    };

    struct BookUpdate {
        BookUpdateType type;
        OrderId order_id;
        Side side;
        Price price;
        Quantity remaining_quantity;

        bool operator==(const BookUpdate&) const = default;
    };

   using Event = std::variant<Trade, BookUpdate>;

    enum class CommandStatus {
        Accepted,
        DuplicateOrderId,
        UnknownOrderId,
        InvalidPrice,
        InvalidQuantity
    };

    struct CommandResult {
        CommandStatus status;
        std::vector<Event> events;

        bool operator==(const CommandResult&) const = default;
    };

    struct BookSnapshot {
        std::vector<Order> bids;
        std::vector<Order> asks;

        bool operator==(const BookSnapshot&) const = default;
    };
}
