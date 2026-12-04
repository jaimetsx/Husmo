#include "husmo/tcp.hpp"

#include <array>
#include <string_view>
#include <utility>

namespace husmo {

std::string tcp_flags_to_string(std::uint8_t flags) {
    // Lowest bit first, the conventional order ("SYN, ACK").
    static constexpr std::array<std::pair<std::uint8_t, std::string_view>, 8> names{{
        {tcp_flag::fin, "FIN"},
        {tcp_flag::syn, "SYN"},
        {tcp_flag::rst, "RST"},
        {tcp_flag::psh, "PSH"},
        {tcp_flag::ack, "ACK"},
        {tcp_flag::urg, "URG"},
        {tcp_flag::ece, "ECE"},
        {tcp_flag::cwr, "CWR"},
    }};
    std::string text;
    for (const auto& [bit, name] : names) {
        if ((flags & bit) != 0) {
            if (!text.empty()) {
                text += ", ";
            }
            text += name;
        }
    }
    return text;
}

ParseResult<TcpSegment> parse_tcp(ByteSpan data) noexcept {
    if (data.size() < tcp_min_header_size) {
        return ParseError::Truncated;
    }

    ByteReader reader(data);
    // The size check above guarantees the fixed 20-byte header is readable.
    TcpHeader header{
        .source_port = *reader.read_u16_be(),
        .destination_port = *reader.read_u16_be(),
        .sequence_number = *reader.read_u32_be(),
        .acknowledgment_number = *reader.read_u32_be(),
    };
    const std::uint8_t data_offset = *reader.read_u8();
    header.flags = *reader.read_u8();
    header.window = *reader.read_u16_be();
    header.checksum = *reader.read_u16_be();
    header.urgent_pointer = *reader.read_u16_be();

    const std::size_t header_length = static_cast<std::size_t>(data_offset >> 4) * 4;
    if (header_length < tcp_min_header_size) {
        return ParseError::InvalidHeaderLength;
    }
    if (header_length > data.size()) {
        return ParseError::Truncated;
    }
    header.header_length = static_cast<std::uint8_t>(header_length);

    return TcpSegment{.header = header, .payload = data.subspan(header_length)};
}

}  // namespace husmo
