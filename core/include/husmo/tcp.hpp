#pragma once

#include "husmo/byte_reader.hpp"
#include "husmo/result.hpp"

#include <cstdint>
#include <string>

namespace husmo {

namespace tcp_flag {
inline constexpr std::uint8_t fin = 0x01;
inline constexpr std::uint8_t syn = 0x02;
inline constexpr std::uint8_t rst = 0x04;
inline constexpr std::uint8_t psh = 0x08;
inline constexpr std::uint8_t ack = 0x10;
inline constexpr std::uint8_t urg = 0x20;
inline constexpr std::uint8_t ece = 0x40;
inline constexpr std::uint8_t cwr = 0x80;
}  // namespace tcp_flag

// Set flags, lowest bit first, e.g. "SYN, ACK". Empty when no flag is set.
[[nodiscard]] std::string tcp_flags_to_string(std::uint8_t flags);

struct TcpHeader {
    std::uint16_t source_port = 0;
    std::uint16_t destination_port = 0;
    std::uint32_t sequence_number = 0;
    std::uint32_t acknowledgment_number = 0;
    std::uint8_t header_length = 0;  // in bytes, options included
    std::uint8_t flags = 0;
    std::uint16_t window = 0;
    std::uint16_t checksum = 0;
    std::uint16_t urgent_pointer = 0;
};

struct TcpSegment {
    TcpHeader header;
    ByteSpan payload;
};

inline constexpr std::size_t tcp_min_header_size = 20;

[[nodiscard]] ParseResult<TcpSegment> parse_tcp(ByteSpan data) noexcept;

}  // namespace husmo
