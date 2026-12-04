#pragma once

#include "husmo/byte_reader.hpp"
#include "husmo/result.hpp"

#include <array>
#include <compare>
#include <cstdint>
#include <string>

namespace husmo {

struct Ipv4Address {
    std::array<std::uint8_t, 4> octets{};

    friend constexpr auto operator<=>(const Ipv4Address&, const Ipv4Address&) = default;
};

// Dotted decimal, e.g. "192.168.1.10".
[[nodiscard]] std::string to_string(const Ipv4Address& address);

namespace ip_protocol {
inline constexpr std::uint8_t icmp = 1;
inline constexpr std::uint8_t tcp = 6;
inline constexpr std::uint8_t udp = 17;
}  // namespace ip_protocol

struct Ipv4Header {
    std::uint8_t header_length = 0;  // in bytes, options included
    std::uint8_t dscp_ecn = 0;
    std::uint16_t total_length = 0;  // header plus payload, as declared
    std::uint16_t identification = 0;
    bool dont_fragment = false;
    bool more_fragments = false;
    std::uint16_t fragment_offset = 0;  // in 8-byte units
    std::uint8_t ttl = 0;
    std::uint8_t protocol = 0;
    std::uint16_t checksum = 0;
    Ipv4Address source;
    Ipv4Address destination;

    [[nodiscard]] bool is_fragment() const noexcept {
        return more_fragments || fragment_offset != 0;
    }
    // Only the first fragment carries the transport header.
    [[nodiscard]] bool is_first_fragment() const noexcept { return fragment_offset == 0; }
};

struct Ipv4Packet {
    Ipv4Header header;
    // Bytes after the header, limited to total_length. Link-layer padding
    // beyond total_length is excluded.
    ByteSpan payload;
    // total_length declares more bytes than were captured.
    bool truncated = false;
    // total_length was 0, as Windows writes for outgoing packets captured
    // before TCP segmentation offload splits them; the payload then runs to
    // the end of the captured data.
    bool length_from_capture = false;
};

inline constexpr std::size_t ipv4_min_header_size = 20;

[[nodiscard]] ParseResult<Ipv4Packet> parse_ipv4(ByteSpan data) noexcept;

}  // namespace husmo
