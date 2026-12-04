#pragma once

#include "husmo/byte_reader.hpp"
#include "husmo/result.hpp"

#include <cstdint>
#include <optional>

namespace husmo {

namespace icmp_type {
inline constexpr std::uint8_t echo_reply = 0;
inline constexpr std::uint8_t destination_unreachable = 3;
inline constexpr std::uint8_t redirect = 5;
inline constexpr std::uint8_t echo_request = 8;
inline constexpr std::uint8_t time_exceeded = 11;
inline constexpr std::uint8_t parameter_problem = 12;
}  // namespace icmp_type

struct IcmpEcho {
    std::uint16_t identifier = 0;
    std::uint16_t sequence_number = 0;
};

struct IcmpHeader {
    std::uint8_t type = 0;
    std::uint8_t code = 0;
    std::uint16_t checksum = 0;
    // Present for echo request/reply messages that include those fields.
    std::optional<IcmpEcho> echo;
};

struct IcmpMessage {
    IcmpHeader header;
    ByteSpan body;  // everything after type, code and checksum
};

inline constexpr std::size_t icmp_min_header_size = 4;

[[nodiscard]] ParseResult<IcmpMessage> parse_icmp(ByteSpan data) noexcept;

}  // namespace husmo
