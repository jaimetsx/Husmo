#include "husmo/ipv4.hpp"

#include <algorithm>
#include <format>

namespace husmo {

std::string to_string(const Ipv4Address& address) {
    const auto& o = address.octets;
    return std::format("{}.{}.{}.{}", o[0], o[1], o[2], o[3]);
}

ParseResult<Ipv4Packet> parse_ipv4(ByteSpan data) noexcept {
    if (data.size() < ipv4_min_header_size) {
        return ParseError::Truncated;
    }

    ByteReader reader(data);
    // The size check above guarantees the fixed 20-byte header is readable.
    const std::uint8_t version_ihl = *reader.read_u8();
    const std::uint8_t dscp_ecn = *reader.read_u8();
    const std::uint16_t total_length = *reader.read_u16_be();
    const std::uint16_t identification = *reader.read_u16_be();
    const std::uint16_t flags_fragment = *reader.read_u16_be();
    const std::uint8_t ttl = *reader.read_u8();
    const std::uint8_t protocol = *reader.read_u8();
    const std::uint16_t checksum = *reader.read_u16_be();

    Ipv4Header header{
        .dscp_ecn = dscp_ecn,
        .total_length = total_length,
        .identification = identification,
        .dont_fragment = (flags_fragment & 0x4000) != 0,
        .more_fragments = (flags_fragment & 0x2000) != 0,
        .fragment_offset = static_cast<std::uint16_t>(flags_fragment & 0x1FFF),
        .ttl = ttl,
        .protocol = protocol,
        .checksum = checksum,
    };
    std::ranges::copy(*reader.read_bytes(4), header.source.octets.begin());
    std::ranges::copy(*reader.read_bytes(4), header.destination.octets.begin());

    if ((version_ihl >> 4) != 4) {
        return ParseError::InvalidVersion;
    }
    const std::size_t header_length = static_cast<std::size_t>(version_ihl & 0x0F) * 4;
    if (header_length < ipv4_min_header_size) {
        return ParseError::InvalidHeaderLength;
    }
    if (header_length > data.size()) {
        return ParseError::Truncated;
    }
    header.header_length = static_cast<std::uint8_t>(header_length);

    // Windows reports 0 for outgoing packets captured before TCP
    // segmentation offload; like Wireshark, trust the captured length then.
    if (total_length == 0) {
        return Ipv4Packet{
            .header = header,
            .payload = data.subspan(header_length),
            .length_from_capture = true,
        };
    }
    if (total_length < header_length) {
        return ParseError::InvalidTotalLength;
    }

    const std::size_t end = std::min<std::size_t>(total_length, data.size());
    return Ipv4Packet{
        .header = header,
        .payload = data.subspan(header_length, end - header_length),
        .truncated = total_length > data.size(),
    };
}

}  // namespace husmo
