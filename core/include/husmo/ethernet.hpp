#pragma once

#include "husmo/byte_reader.hpp"
#include "husmo/result.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <string>

namespace husmo {

using MacAddress = std::array<std::uint8_t, 6>;

// Formats as lowercase colon-separated hex, e.g. "00:1a:2b:3c:4d:5e".
[[nodiscard]] std::string to_string(const MacAddress& address);

namespace ether_type {
inline constexpr std::uint16_t ipv4 = 0x0800;
inline constexpr std::uint16_t arp = 0x0806;
inline constexpr std::uint16_t vlan = 0x8100;
inline constexpr std::uint16_t ipv6 = 0x86DD;
}  // namespace ether_type

struct EthernetHeader {
    MacAddress destination{};
    MacAddress source{};
    // Type of the payload. For an 802.1Q tagged frame this is the inner type.
    std::uint16_t ether_type = 0;
    std::optional<std::uint16_t> vlan_id;
};

struct EthernetFrame {
    EthernetHeader header;
    ByteSpan payload;
};

inline constexpr std::size_t ethernet_header_size = 14;
inline constexpr std::size_t vlan_tag_size = 4;

// Parses an Ethernet II header, with at most one 802.1Q VLAN tag.
[[nodiscard]] ParseResult<EthernetFrame> parse_ethernet(ByteSpan data) noexcept;

}  // namespace husmo
