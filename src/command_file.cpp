#include "nanobook/command_file.hpp"

#include "nanobook/command_codec.hpp"

#include <cstdint>
#include <fstream>
#include <limits>
#include <vector>

namespace nanobook {

bool write_command_file(const std::filesystem::path& path, std::span<const Command> commands) {
    const std::vector<std::uint8_t> bytes = encode_commands(commands);
    std::ofstream output(path, std::ios::binary | std::ios::trunc);

    if (!output) {
        return false;
    }

    output.write(reinterpret_cast<const char*>(bytes.data()),
                 static_cast<std::streamsize>(bytes.size()));

    return output.good();
}

std::optional<std::vector<Command>> read_command_file(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary | std::ios::ate);

    if (!input) {
        return std::nullopt;
    }

    const std::streampos end = input.tellg();
    if (end < 0) {
        return std::nullopt;
    }

    const auto size = static_cast<std::uintmax_t>(end);
    if (size > std::numeric_limits<std::size_t>::max()) {
        return std::nullopt;
    }

    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(size));
    input.seekg(0, std::ios::beg);

    if (!bytes.empty()) {
        input.read(reinterpret_cast<char*>(bytes.data()),
                   static_cast<std::streamsize>(bytes.size()));
    }

    if (!input) {
        return std::nullopt;
    }

    return decode_commands(bytes);
}

} // namespace nanobook
