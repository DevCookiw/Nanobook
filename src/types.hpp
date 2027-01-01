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
    };

    struct Trade {
        OrderId resting_order_id;
        OrderId incoming_order_id;
        Price price;
        Quantity quantity;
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
    };
}
