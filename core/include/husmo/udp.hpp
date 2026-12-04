#pragma once

#include "husmo/byte_reader.hpp"
#include "husmo/result.hpp"

#include <cstdint>

namespace husmo {

struct UdpHeader {
    std::uint16_t source_port = 0;
    std::uint16_t destination_port = 0;
    std::uint16_t length = 0;  // header plus payload, as declared
    std::uint16_t checksum = 0;
};

struct UdpDatagram {
    UdpHeader header;
    ByteSpan payload;  // limited to the declared length
    bool truncated = false;  // the declared length exceeds the captured data
};

inline constexpr std::size_t udp_header_size = 8;

[[nodiscard]] ParseResult<UdpDatagram> parse_udp(ByteSpan data) noexcept;

}  // namespace husmo
