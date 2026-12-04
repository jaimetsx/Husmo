#pragma once

// Builds well-formed synthetic frames for tests, with correct lengths and
// checksums. Tests then truncate or corrupt them to exercise error paths.

#include "husmo/byte_reader.hpp"
#include "husmo/ethernet.hpp"
#include "husmo/icmp.hpp"
#include "husmo/ipv4.hpp"
#include "husmo/packet.hpp"
#include "husmo/tcp.hpp"

#include <cstdint>
#include <utility>
#include <vector>

namespace husmo::test {

using Bytes = std::vector<std::uint8_t>;

inline constexpr MacAddress host_mac{0x02, 0x00, 0x00, 0x00, 0x00, 0x01};
inline constexpr MacAddress gateway_mac{0x02, 0x00, 0x00, 0x00, 0x00, 0x02};

inline void put_u16(Bytes& out, std::uint16_t value) {
    out.push_back(static_cast<std::uint8_t>(value >> 8));
    out.push_back(static_cast<std::uint8_t>(value));
}

inline void put_u32(Bytes& out, std::uint32_t value) {
    put_u16(out, static_cast<std::uint16_t>(value >> 16));
    put_u16(out, static_cast<std::uint16_t>(value));
}

inline void put_bytes(Bytes& out, ByteSpan bytes) {
    out.insert(out.end(), bytes.begin(), bytes.end());
}

// RFC 1071 one's complement checksum. `sum` carries a partial sum, e.g. the
// TCP/UDP pseudo-header.
inline std::uint16_t internet_checksum(ByteSpan data, std::uint32_t sum = 0) {
    for (std::size_t i = 0; i < data.size(); i += 2) {
        const std::uint32_t high = data[i];
        const std::uint32_t low = i + 1 < data.size() ? data[i + 1] : 0;
        sum += (high << 8) | low;
    }
    while ((sum >> 16) != 0) {
        sum = (sum & 0xFFFF) + (sum >> 16);
    }
    return static_cast<std::uint16_t>(~sum);
}

struct Ipv4Spec {
    Ipv4Address source{{192, 168, 1, 10}};
    Ipv4Address destination{{93, 184, 216, 34}};
    std::uint8_t ttl = 64;
    std::uint16_t identification = 0x1c46;
    bool more_fragments = false;
    std::uint16_t fragment_offset = 0;  // in 8-byte units
};

struct TcpSpec {
    std::uint16_t source_port = 51234;
    std::uint16_t destination_port = 443;
    std::uint32_t sequence_number = 1000;
    std::uint32_t acknowledgment_number = 0;
    std::uint8_t flags = tcp_flag::syn;
    std::uint16_t window = 64240;
};

inline Bytes ethernet(std::uint16_t type, ByteSpan payload, const MacAddress& destination = gateway_mac,
                      const MacAddress& source = host_mac) {
    Bytes out;
    put_bytes(out, destination);
    put_bytes(out, source);
    put_u16(out, type);
    put_bytes(out, payload);
    return out;
}

inline Bytes ipv4(const Ipv4Spec& spec, std::uint8_t protocol, ByteSpan payload) {
    Bytes out;
    out.push_back(0x45);
    out.push_back(0x00);
    put_u16(out, static_cast<std::uint16_t>(ipv4_min_header_size + payload.size()));
    put_u16(out, spec.identification);
    const std::uint16_t flags = spec.more_fragments ? 0x2000 : 0x4000;
    put_u16(out, static_cast<std::uint16_t>(flags | (spec.fragment_offset & 0x1FFF)));
    out.push_back(spec.ttl);
    out.push_back(protocol);
    put_u16(out, 0);  // checksum placeholder
    put_bytes(out, spec.source.octets);
    put_bytes(out, spec.destination.octets);
    const std::uint16_t checksum = internet_checksum(out);
    out[10] = static_cast<std::uint8_t>(checksum >> 8);
    out[11] = static_cast<std::uint8_t>(checksum);
    put_bytes(out, payload);
    return out;
}

inline std::uint32_t pseudo_header_sum(const Ipv4Spec& ip, std::uint8_t protocol,
                                       std::size_t length) {
    Bytes pseudo;
    put_bytes(pseudo, ip.source.octets);
    put_bytes(pseudo, ip.destination.octets);
    pseudo.push_back(0);
    pseudo.push_back(protocol);
    put_u16(pseudo, static_cast<std::uint16_t>(length));
    std::uint32_t sum = 0;
    for (std::size_t i = 0; i < pseudo.size(); i += 2) {
        sum += (static_cast<std::uint32_t>(pseudo[i]) << 8) | pseudo[i + 1];
    }
    return sum;
}

inline void store_checksum(Bytes& segment, std::size_t offset, std::uint16_t checksum) {
    segment[offset] = static_cast<std::uint8_t>(checksum >> 8);
    segment[offset + 1] = static_cast<std::uint8_t>(checksum);
}

inline Bytes tcp(const Ipv4Spec& ip, const TcpSpec& spec, ByteSpan payload) {
    Bytes out;
    put_u16(out, spec.source_port);
    put_u16(out, spec.destination_port);
    put_u32(out, spec.sequence_number);
    put_u32(out, spec.acknowledgment_number);
    out.push_back(0x50);  // data offset 5
    out.push_back(spec.flags);
    put_u16(out, spec.window);
    put_u16(out, 0);  // checksum placeholder
    put_u16(out, 0);  // urgent pointer
    put_bytes(out, payload);
    store_checksum(out, 16,
                   internet_checksum(out, pseudo_header_sum(ip, ip_protocol::tcp, out.size())));
    return out;
}

inline Bytes udp(const Ipv4Spec& ip, std::uint16_t source_port, std::uint16_t destination_port,
                 ByteSpan payload) {
    Bytes out;
    put_u16(out, source_port);
    put_u16(out, destination_port);
    put_u16(out, static_cast<std::uint16_t>(8 + payload.size()));
    put_u16(out, 0);  // checksum placeholder
    put_bytes(out, payload);
    store_checksum(out, 6,
                   internet_checksum(out, pseudo_header_sum(ip, ip_protocol::udp, out.size())));
    return out;
}

inline Bytes icmp_echo(std::uint8_t type, std::uint16_t identifier, std::uint16_t sequence,
                       ByteSpan payload) {
    Bytes out{type, 0x00, 0x00, 0x00};
    put_u16(out, identifier);
    put_u16(out, sequence);
    put_bytes(out, payload);
    store_checksum(out, 2, internet_checksum(out));
    return out;
}

// Complete Ethernet frames.

inline Bytes tcp_frame(const Ipv4Spec& ip = {}, const TcpSpec& spec = {}, ByteSpan payload = {}) {
    return ethernet(ether_type::ipv4, ipv4(ip, ip_protocol::tcp, tcp(ip, spec, payload)));
}

inline Bytes udp_frame(const Ipv4Spec& ip = {}, std::uint16_t source_port = 5353,
                       std::uint16_t destination_port = 53, ByteSpan payload = {}) {
    return ethernet(ether_type::ipv4,
                    ipv4(ip, ip_protocol::udp, udp(ip, source_port, destination_port, payload)));
}

inline Bytes icmp_frame(const Ipv4Spec& ip = {}, std::uint8_t type = 8, std::uint16_t identifier = 1,
                        std::uint16_t sequence = 1, ByteSpan payload = {}) {
    return ethernet(ether_type::ipv4,
                    ipv4(ip, ip_protocol::icmp, icmp_echo(type, identifier, sequence, payload)));
}

inline PacketRecord make_record(Bytes data, Timestamp timestamp = {}) {
    PacketRecord record;
    record.timestamp = timestamp;
    record.original_length = static_cast<std::uint32_t>(data.size());
    record.data = std::move(data);
    return record;
}

}  // namespace husmo::test
