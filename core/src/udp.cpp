#include "husmo/udp.hpp"

#include <algorithm>

namespace husmo {

ParseResult<UdpDatagram> parse_udp(ByteSpan data) noexcept {
    if (data.size() < udp_header_size) {
        return ParseError::Truncated;
    }

    ByteReader reader(data);
    // The size check above guarantees the 8-byte header is readable.
    const UdpHeader header{
        .source_port = *reader.read_u16_be(),
        .destination_port = *reader.read_u16_be(),
        .length = *reader.read_u16_be(),
        .checksum = *reader.read_u16_be(),
    };
    if (header.length < udp_header_size) {
        return ParseError::InvalidTotalLength;
    }

    const std::size_t end = std::min<std::size_t>(header.length, data.size());
    return UdpDatagram{
        .header = header,
        .payload = data.subspan(udp_header_size, end - udp_header_size),
        .truncated = header.length > data.size(),
    };
}

}  // namespace husmo
