#include "protocol_style.hpp"

#include <variant>

namespace husmo::gui {

ProtocolKind classify(const DecodedPacket& packet) noexcept {
    if (packet.failure) {
        return ProtocolKind::Malformed;
    }
    if (std::holds_alternative<TcpHeader>(packet.transport)) {
        return ProtocolKind::Tcp;
    }
    if (std::holds_alternative<UdpHeader>(packet.transport)) {
        return ProtocolKind::Udp;
    }
    if (std::holds_alternative<IcmpHeader>(packet.transport)) {
        return ProtocolKind::Icmp;
    }
    if (packet.ipv4) {
        return ProtocolKind::Ipv4;
    }
    if (packet.ethernet && packet.ethernet->ether_type == ether_type::arp) {
        return ProtocolKind::Arp;
    }
    return ProtocolKind::Other;
}

// Light tints are pale enough for black text, dark tints deep enough for
// white text; each pair keeps the same hue so a protocol is recognizable in
// both schemes. Dark tints are kept low in saturation so that a screen full
// of one protocol does not look like a selection.
QColor rowBackground(ProtocolKind kind, ColorScheme scheme) noexcept {
    const bool dark = scheme == ColorScheme::Dark;
    switch (kind) {
    case ProtocolKind::Tcp: return dark ? QColor(0x2c, 0x2a, 0x3d) : QColor(0xe9, 0xe6, 0xff);
    case ProtocolKind::Udp: return dark ? QColor(0x22, 0x2e, 0x38) : QColor(0xdc, 0xef, 0xff);
    case ProtocolKind::Icmp: return dark ? QColor(0x38, 0x29, 0x39) : QColor(0xfb, 0xe3, 0xfd);
    case ProtocolKind::Ipv4: return dark ? QColor(0x24, 0x33, 0x28) : QColor(0xe2, 0xf5, 0xe0);
    case ProtocolKind::Arp: return dark ? QColor(0x38, 0x33, 0x22) : QColor(0xfb, 0xf0, 0xd2);
    case ProtocolKind::Malformed: return dark ? QColor(0x5c, 0x24, 0x24) : QColor(0xff, 0xcd, 0xcd);
    case ProtocolKind::Other: return {};
    }
    return {};
}

QColor rowForeground(ProtocolKind kind, ColorScheme scheme) noexcept {
    if (kind == ProtocolKind::Other) {
        return {};
    }
    // Fixed text colors: a tinted row must stay readable even if the palette
    // and the tints disagree, e.g. a light palette under a dark tint.
    return scheme == ColorScheme::Dark ? QColor(0xf2, 0xf2, 0xf2) : QColor(0x1a, 0x1a, 0x1a);
}

QColor accentColor(ProtocolKind kind) noexcept {
    switch (kind) {
    case ProtocolKind::Tcp: return {0x6c, 0x5c, 0xe7};
    case ProtocolKind::Udp: return {0x2d, 0x8c, 0xd8};
    case ProtocolKind::Icmp: return {0xc0, 0x4f, 0xc8};
    case ProtocolKind::Ipv4: return {0x3c, 0xa5, 0x5c};
    case ProtocolKind::Arp: return {0xd9, 0xa4, 0x1b};
    case ProtocolKind::Malformed: return {0xd6, 0x3c, 0x3c};
    case ProtocolKind::Other: return {0x8a, 0x8f, 0x98};
    }
    return {};
}

}  // namespace husmo::gui
