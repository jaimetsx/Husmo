#include "husmo/icmp.hpp"

namespace husmo {

ParseResult<IcmpMessage> parse_icmp(ByteSpan data) noexcept {
    if (data.size() < icmp_min_header_size) {
        return ParseError::Truncated;
    }

    ByteReader reader(data);
    // The size check above guarantees the 4-byte header is readable.
    IcmpHeader header{
        .type = *reader.read_u8(),
        .code = *reader.read_u8(),
        .checksum = *reader.read_u16_be(),
    };
    const ByteSpan body = reader.rest();

    if (header.type == icmp_type::echo_request || header.type == icmp_type::echo_reply) {
        const auto identifier = reader.read_u16_be();
        const auto sequence_number = reader.read_u16_be();
        if (identifier && sequence_number) {
            header.echo = IcmpEcho{.identifier = *identifier, .sequence_number = *sequence_number};
        }
    }

    return IcmpMessage{.header = header, .body = body};
}

}  // namespace husmo
