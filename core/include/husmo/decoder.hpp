#pragma once

#include "husmo/byte_reader.hpp"
#include "husmo/ethernet.hpp"
#include "husmo/icmp.hpp"
#include "husmo/ipv4.hpp"
#include "husmo/result.hpp"
#include "husmo/tcp.hpp"
#include "husmo/udp.hpp"

#include <optional>
#include <string_view>
#include <variant>

namespace husmo {

enum class Layer { Ethernet, Ipv4, Tcp, Udp, Icmp };

[[nodiscard]] std::string_view layer_name(Layer layer) noexcept;

struct DecodeFailure {
    Layer layer;
    ParseError error;
};

using TransportHeader = std::variant<std::monostate, TcpHeader, UdpHeader, IcmpHeader>;

// Every layer that could be decoded. The headers are copies, so the result
// does not refer to the original bytes and can outlive them.
struct DecodedPacket {
    std::optional<EthernetHeader> ethernet;
    std::optional<Ipv4Header> ipv4;
    TransportHeader transport;
    // Set when a header was malformed; decoding stops at that layer.
    std::optional<DecodeFailure> failure;
    // A length field declared more bytes than were captured.
    bool truncated = false;
};

// Decodes an Ethernet frame as deep as husmo understands. Never fails:
// unsupported protocols simply leave the deeper layers empty.
[[nodiscard]] DecodedPacket decode_ethernet(ByteSpan frame) noexcept;

}  // namespace husmo
