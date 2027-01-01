#include "nanobook/command_codec.hpp"

#include <bit>
#include <cstddef>
#include <limits>
#include <variant>

namespace nanobook {
namespace {

constexpr std::uint8_t magic[] = {'N', 'B', 'K', 'C'};
constexpr std::uint16_t format_version = 1;

enum class WireCommandType : std::uint8_t {
    Limit = 1,
    Market = 2,
    Cancel = 3,
    Modify = 4
};

void append_u8(std::vector<std::uint8_t>& bytes, std::uint8_t value) {
    bytes.push_back(value);
}

void append_u16(std::vector<std::uint8_t>& bytes, std::uint16_t value) {
    for (unsigned shift = 0; shift < 16; shift += 8) {
        bytes.push_back(static_cast<std::uint8_t>(value >> shift));
    }
}

void append_u32(std::vector<std::uint8_t>& bytes, std::uint32_t value) {
    for (unsigned shift = 0; shift < 32; shift += 8) {
        bytes.push_back(static_cast<std::uint8_t>(value >> shift));
    }
}

void append_u64(std::vector<std::uint8_t>& bytes, std::uint64_t value) {
    for (unsigned shift = 0; shift < 64; shift += 8) {
        bytes.push_back(static_cast<std::uint8_t>(value >> shift));
    }
}

void append_side(std::vector<std::uint8_t>& bytes, Side side) {
    append_u8(bytes, side == Side::Buy ? 0 : 1);
}

void append_price(std::vector<std::uint8_t>& bytes, Price price) {
    append_u64(bytes, std::bit_cast<std::uint64_t>(price));
}

struct CommandEncoder {
    std::vector<std::uint8_t>& bytes;

    void operator()(const LimitCommand& command) const {
        append_u8(bytes, static_cast<std::uint8_t>(WireCommandType::Limit));
        append_u64(bytes, command.order.id);
        append_side(bytes, command.order.side);
        append_price(bytes, command.order.price);
        append_u32(bytes, command.order.quantity);
    }

    void operator()(const MarketCommand& command) const {
        append_u8(bytes, static_cast<std::uint8_t>(WireCommandType::Market));
        append_u64(bytes, command.id);
        append_side(bytes, command.side);
        append_u32(bytes, command.quantity);
    }

    void operator()(const CancelCommand& command) const {
        append_u8(bytes, static_cast<std::uint8_t>(WireCommandType::Cancel));
        append_u64(bytes, command.id);
    }

    void operator()(const ModifyCommand& command) const {
        append_u8(bytes, static_cast<std::uint8_t>(WireCommandType::Modify));
        append_u64(bytes, command.id);
        append_price(bytes, command.new_price);
        append_u32(bytes, command.new_quantity);
    }
};

class Reader {
public:
    explicit Reader(std::span<const std::uint8_t> bytes)
        : bytes_(bytes) {
    }

    std::optional<std::uint8_t> read_u8() {
        if (remaining() < 1) {
            return std::nullopt;
        }

        return bytes_[position_++];
    }

    std::optional<std::uint16_t> read_u16() {
        const auto value = read_unsigned<std::uint16_t>(2);
        return value;
    }

    std::optional<std::uint32_t> read_u32() {
        const auto value = read_unsigned<std::uint32_t>(4);
        return value;
    }

    std::optional<std::uint64_t> read_u64() {
        const auto value = read_unsigned<std::uint64_t>(8);
        return value;
    }

    std::size_t remaining() const {
        return bytes_.size() - position_;
    }

private:
    template <typename Unsigned>
    std::optional<Unsigned> read_unsigned(std::size_t byte_count) {
        if (remaining() < byte_count) {
            return std::nullopt;
        }

        Unsigned value = 0;
        for (std::size_t index = 0; index < byte_count; ++index) {
            value |= static_cast<Unsigned>(bytes_[position_++]) << (index * 8);
        }

        return value;
    }

    std::span<const std::uint8_t> bytes_;
    std::size_t position_ = 0;
};

std::optional<Side> read_side(Reader& reader) {
    const auto value = reader.read_u8();
    if (!value.has_value()) {
        return std::nullopt;
    }

    if (*value == 0) {
        return Side::Buy;
    }

    if (*value == 1) {
        return Side::Sell;
    }

    return std::nullopt;
}

std::optional<Price> read_price(Reader& reader) {
    const auto value = reader.read_u64();
    if (!value.has_value()) {
        return std::nullopt;
    }

    return std::bit_cast<Price>(*value);
}

} // namespace

std::vector<std::uint8_t> encode_commands(
    std::span<const Command> commands
) {
    std::vector<std::uint8_t> bytes;

    for (const std::uint8_t value : magic) {
        append_u8(bytes, value);
    }
    append_u16(bytes, format_version);
    append_u64(bytes, static_cast<std::uint64_t>(commands.size()));

    for (const Command& command : commands) {
        std::visit(CommandEncoder{bytes}, command);
    }

    return bytes;
}

std::optional<std::vector<Command>> decode_commands(
    std::span<const std::uint8_t> bytes
) {
    Reader reader(bytes);

    for (const std::uint8_t expected : magic) {
        const auto actual = reader.read_u8();
        if (!actual.has_value() || *actual != expected) {
            return std::nullopt;
        }
    }

    const auto version = reader.read_u16();
    if (!version.has_value() || *version != format_version) {
        return std::nullopt;
    }

    const auto command_count = reader.read_u64();
    if (!command_count.has_value()) {
        return std::nullopt;
    }

    if (*command_count > reader.remaining()) {
        return std::nullopt;
    }

    std::vector<Command> commands;
    commands.reserve(static_cast<std::size_t>(*command_count));

    for (std::uint64_t index = 0; index < *command_count; ++index) {
        const auto raw_type = reader.read_u8();
        if (!raw_type.has_value()) {
            return std::nullopt;
        }

        switch (static_cast<WireCommandType>(*raw_type)) {
        case WireCommandType::Limit: {
            const auto id = reader.read_u64();
            const auto side = read_side(reader);
            const auto price = read_price(reader);
            const auto quantity = reader.read_u32();
            if (!id || !side || !price || !quantity) {
                return std::nullopt;
            }
            commands.push_back(LimitCommand{Order{*id, *side, *price, *quantity}});
            break;
        }
        case WireCommandType::Market: {
            const auto id = reader.read_u64();
            const auto side = read_side(reader);
            const auto quantity = reader.read_u32();
            if (!id || !side || !quantity) {
                return std::nullopt;
            }
            commands.push_back(MarketCommand{*id, *side, *quantity});
            break;
        }
        case WireCommandType::Cancel: {
            const auto id = reader.read_u64();
            if (!id) {
                return std::nullopt;
            }
            commands.push_back(CancelCommand{*id});
            break;
        }
        case WireCommandType::Modify: {
            const auto id = reader.read_u64();
            const auto price = read_price(reader);
            const auto quantity = reader.read_u32();
            if (!id || !price || !quantity) {
                return std::nullopt;
            }
            commands.push_back(ModifyCommand{*id, *price, *quantity});
            break;
        }
        default:
            return std::nullopt;
        }
    }

    if (reader.remaining() != 0) {
        return std::nullopt;
    }

    return commands;
}

} // namespace nanobook
