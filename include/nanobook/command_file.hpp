#pragma once

#include "nanobook/commands.hpp"

#include <filesystem>
#include <optional>
#include <span>
#include <vector>

namespace nanobook {

bool write_command_file(const std::filesystem::path& path, std::span<const Command> commands);

std::optional<std::vector<Command>> read_command_file(const std::filesystem::path& path);

} // namespace nanobook
