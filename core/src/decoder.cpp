#include "husmo/decoder.hpp"

namespace husmo {

namespace {

void decode_transport(const Ipv4Packet& ip, DecodedPacket& packet) noexcept {
    switch (ip.header.protocol) {
    case ip_protocol::tcp:
        if (const auto tcp = parse_tcp(ip.payload)) {
            packet.transport = tcp->header;
        } else {
            packet.failure = DecodeFailure{Layer::Tcp, tcp.error()};
        }
        break;
    case ip_protocol::udp:
        if (const auto udp = parse_udp(ip.payload)) {
            packet.transport = udp->header;
            packet.truncated = packet.truncated || udp->truncated;
        } else {
            packet.failure = DecodeFailure{Layer::Udp, udp.error()};
        }
        break;
    case ip_protocol::icmp:
        if (const auto icmp = parse_icmp(ip.payload)) {
            packet.transport = icmp->header;
        } else {
            packet.failure = DecodeFailure{Layer::Icmp, icmp.error()};
        }
        break;
    default:
        break;
    }
}

}  // namespace

std::string_view layer_name(Layer layer) noexcept {
    switch (layer) {
    case Layer::Ethernet: return "Ethernet";
    case Layer::Ipv4: return "IPv4";
    case Layer::Tcp: return "TCP";
    case Layer::Udp: return "UDP";
    case Layer::Icmp: return "ICMP";
    }
    return "?";
}

DecodedPacket decode_ethernet(ByteSpan frame) noexcept {
    DecodedPacket packet;

    const auto ethernet = parse_ethernet(frame);
    if (!ethernet) {
        packet.failure = DecodeFailure{Layer::Ethernet, ethernet.error()};
        return packet;
    }
    packet.ethernet = ethernet->header;
    if (ethernet->header.ether_type != ether_type::ipv4) {
        return packet;
    }

    const auto ip = parse_ipv4(ethernet->payload);
    if (!ip) {
        packet.failure = DecodeFailure{Layer::Ipv4, ip.error()};
        return packet;
    }
    packet.ipv4 = ip->header;
    packet.truncated = ip->truncated;

    // Later fragments start in the middle of the transport payload.
    if (ip->header.is_first_fragment()) {
        decode_transport(*ip, packet);
    }
    return packet;
}

}  // namespace husmo
