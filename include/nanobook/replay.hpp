#pragma once

#include "nanobook/commands.hpp"
#include "nanobook/reference_order_book.hpp"

#include <span>
#include <vector>

namespace nanobook {

CommandResult process_command(ReferenceOrderBook& book, const Command& command);

std::vector<CommandResult> replay_commands(ReferenceOrderBook& book,
                                           std::span<const Command> commands);

} // namespace nanobook
