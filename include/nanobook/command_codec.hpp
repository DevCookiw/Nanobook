#pragma once

#include "nanobook/commands.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace nanobook {

std::vector<std::uint8_t> encode_commands(
    std::span<const Command> commands
);

std::optional<std::vector<Command>> decode_commands(
    std::span<const std::uint8_t> bytes
);

} // namespace nanobook
