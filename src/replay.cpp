#include "nanobook/replay.hpp"

#include <variant>

namespace nanobook {
namespace {

struct CommandProcessor {
    ReferenceOrderBook& book;

    CommandResult operator()(const LimitCommand& command) const {
        return book.add_limit(command.order);
    }

    CommandResult operator()(const MarketCommand& command) const {
        return book.add_market(
            command.id,
            command.side,
            command.quantity
        );
    }

    CommandResult operator()(const CancelCommand& command) const {
        return book.cancel(command.id);
    }

    CommandResult operator()(const ModifyCommand& command) const {
        return book.modify(
            command.id,
            command.new_price,
            command.new_quantity
        );
    }
};

} // namespace

CommandResult process_command(
    ReferenceOrderBook& book,
    const Command& command
) {
    return std::visit(CommandProcessor{book}, command);
}

std::vector<CommandResult> replay_commands(
    ReferenceOrderBook& book,
    std::span<const Command> commands
) {
    std::vector<CommandResult> results;
    results.reserve(commands.size());

    for (const Command& command : commands) {
        results.push_back(process_command(book, command));
    }

    return results;
}

} // namespace nanobook
