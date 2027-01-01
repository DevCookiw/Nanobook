#pragma once

#include "nanobook/types.hpp"

#include <variant>

namespace nanobook {

struct LimitCommand {
    Order order;

    bool operator==(const LimitCommand&) const = default;
};

struct MarketCommand {
    OrderId id;
    Side side;
    Quantity quantity;

    bool operator==(const MarketCommand&) const = default;
};

struct CancelCommand {
    OrderId id;

    bool operator==(const CancelCommand&) const = default;
};

struct ModifyCommand {
    OrderId id;
    Price new_price;
    Quantity new_quantity;

    bool operator==(const ModifyCommand&) const = default;
};

using Command = std::variant<
    LimitCommand,
    MarketCommand,
    CancelCommand,
    ModifyCommand
>;

} // namespace nanobook
