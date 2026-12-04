#include "husmo/format.hpp"

#include <algorithm>
#include <format>
#include <vector>

namespace husmo {

namespace {

[[nodiscard]] std::string icmp_description(const IcmpHeader& icmp, Language language) {
    std::string description = icmp_type_description(icmp.type, icmp.code, language);
    if (icmp.echo) {
        description += std::format(" id={} seq={}", icmp.echo->identifier,
                                   icmp.echo->sequence_number);
    }
    return description;
}

// Sets source and destination: IPv4 address (plus port for TCP/UDP), or the
// MAC address for frames that are not IPv4.
void set_endpoints(const DecodedPacket& packet, SummaryFields& fields) {
    if (packet.ipv4) {
        fields.source = to_string(packet.ipv4->source);
        fields.destination = to_string(packet.ipv4->destination);
        const auto add_ports = [&](std::uint16_t source_port, std::uint16_t destination_port) {
            fields.source += std::format(":{}", source_port);
            fields.destination += std::format(":{}", destination_port);
        };
        if (const auto* tcp = std::get_if<TcpHeader>(&packet.transport)) {
            add_ports(tcp->source_port, tcp->destination_port);
        } else if (const auto* udp = std::get_if<UdpHeader>(&packet.transport)) {
            add_ports(udp->source_port, udp->destination_port);
        }
    } else if (packet.ethernet) {
        fields.source = to_string(packet.ethernet->source);
        fields.destination = to_string(packet.ethernet->destination);
    }
}

[[nodiscard]] std::vector<std::string> details(const PacketRecord& record,
                                               const DecodedPacket& packet, Language language) {
    std::vector<std::string> notes;

    if (const auto* tcp = std::get_if<TcpHeader>(&packet.transport)) {
        if (const std::string flags = tcp_flags_to_string(tcp->flags); !flags.empty()) {
            notes.push_back(flags);
        }
    } else if (const auto* icmp = std::get_if<IcmpHeader>(&packet.transport)) {
        notes.push_back(icmp_description(*icmp, language));
    }

    if (packet.failure) {
        notes.push_back(translate(Text::Malformed, language, layer_name(packet.failure->layer),
                                  parse_error_text(packet.failure->error, language)));
    } else if (packet.ipv4) {
        const Ipv4Header& ip = *packet.ipv4;
        if (ip.is_fragment()) {
            notes.push_back(translate(Text::Fragment, language, ip.fragment_offset * 8));
        }
        if (ip.is_first_fragment() && std::holds_alternative<std::monostate>(packet.transport)) {
            notes.push_back(translate(Text::IpProtocol, language, ip.protocol));
        }
    } else if (packet.ethernet) {
        notes.emplace_back(text(Text::NotDecoded, language));
    }

    if (packet.truncated || record.data.size() < record.original_length) {
        notes.emplace_back(text(Text::Truncated, language));
    }
    return notes;
}

}  // namespace

std::string_view parse_error_text(ParseError error, Language language) noexcept {
    switch (error) {
    case ParseError::Truncated: return text(Text::ErrorTruncated, language);
    case ParseError::InvalidVersion: return text(Text::ErrorInvalidVersion, language);
    case ParseError::InvalidHeaderLength: return text(Text::ErrorInvalidHeaderLength, language);
    case ParseError::InvalidTotalLength: return text(Text::ErrorInvalidTotalLength, language);
    }
    return text(Text::ErrorTruncated, language);
}

std::string icmp_type_description(std::uint8_t type, std::uint8_t code, Language language) {
    switch (type) {
    case icmp_type::echo_reply: return std::string(text(Text::IcmpEchoReply, language));
    case icmp_type::destination_unreachable:
        return std::string(text(Text::IcmpDestinationUnreachable, language));
    case icmp_type::redirect: return std::string(text(Text::IcmpRedirect, language));
    case icmp_type::echo_request: return std::string(text(Text::IcmpEchoRequest, language));
    case icmp_type::time_exceeded: return std::string(text(Text::IcmpTimeExceeded, language));
    case icmp_type::parameter_problem:
        return std::string(text(Text::IcmpParameterProblem, language));
    default: return translate(Text::IcmpOther, language, type, code);
    }
}

std::string format_time_of_day(const Timestamp& timestamp, const std::chrono::time_zone* zone) {
    using namespace std::chrono;
    // Keeps arithmetic far from overflow whatever a capture file claims.
    constexpr std::int64_t max_seconds = 253'402'300'799;  // 9999-12-31T23:59:59Z
    const std::int64_t clamped = std::clamp<std::int64_t>(timestamp.seconds, 0, max_seconds);
    const sys_time<microseconds> time{seconds{clamped} +
                                      microseconds{timestamp.nanoseconds / 1000}};
    if (zone != nullptr) {
        return std::format("{:%T}", zoned_time{zone, time});
    }
    return std::format("{:%T}", time);
}

std::string protocol_name(const DecodedPacket& packet) {
    if (std::holds_alternative<TcpHeader>(packet.transport)) {
        return "TCP";
    }
    if (std::holds_alternative<UdpHeader>(packet.transport)) {
        return "UDP";
    }
    if (std::holds_alternative<IcmpHeader>(packet.transport)) {
        return "ICMP";
    }
    if (packet.failure) {
        if (packet.failure->layer == Layer::Ethernet) {
            return "ETH";
        }
        return std::string(layer_name(packet.failure->layer));
    }
    if (packet.ipv4) {
        return "IPv4";
    }
    if (packet.ethernet) {
        switch (packet.ethernet->ether_type) {
        case ether_type::arp: return "ARP";
        case ether_type::ipv6: return "IPv6";
        default: return std::format("0x{:04x}", packet.ethernet->ether_type);
        }
    }
    return "?";
}

SummaryFields summarize(const PacketRecord& record, const DecodedPacket& packet,
                        const FormatOptions& options) {
    SummaryFields fields;
    fields.time = format_time_of_day(record.timestamp, options.time_zone);
    fields.protocol = protocol_name(packet);
    set_endpoints(packet, fields);
    fields.length = std::max<std::size_t>(record.original_length, record.data.size());
    fields.details = details(record, packet, options.language);
    fields.malformed = packet.failure.has_value();
    return fields;
}

std::string format_summary(const PacketRecord& record, const DecodedPacket& packet,
                           const FormatOptions& options) {
    const SummaryFields fields = summarize(record, packet, options);

    std::string endpoints;
    if (!fields.source.empty()) {
        endpoints = std::format("{} -> {}", fields.source, fields.destination);
    }
    std::string notes;
    for (const std::string& note : fields.details) {
        notes += std::format(" [{}]", note);
    }

    return std::format("{}  {:<6} {:<46} {:>6} {}{}", fields.time, fields.protocol, endpoints,
                       fields.length, text(Text::Bytes, options.language), notes);
}

}  // namespace husmo
