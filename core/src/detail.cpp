#include "husmo/detail.hpp"

#include "husmo/decoder.hpp"
#include "husmo/ethernet.hpp"
#include "husmo/format.hpp"
#include "husmo/icmp.hpp"
#include "husmo/ipv4.hpp"
#include "husmo/tcp.hpp"
#include "husmo/udp.hpp"

#include <algorithm>
#include <format>
#include <utility>

namespace husmo {

namespace {

[[nodiscard]] std::string ether_type_label(std::uint16_t type) {
    switch (type) {
    case ether_type::ipv4: return std::format("IPv4 (0x{:04x})", type);
    case ether_type::arp: return std::format("ARP (0x{:04x})", type);
    case ether_type::ipv6: return std::format("IPv6 (0x{:04x})", type);
    default: return std::format("0x{:04x}", type);
    }
}

[[nodiscard]] std::string ip_protocol_label(std::uint8_t protocol) {
    switch (protocol) {
    case ip_protocol::tcp: return std::format("TCP ({})", protocol);
    case ip_protocol::udp: return std::format("UDP ({})", protocol);
    case ip_protocol::icmp: return std::format("ICMP ({})", protocol);
    default: return std::format("{}", protocol);
    }
}

// Builds the node list for one frame. Each layer method receives the offset
// where its header starts in the frame and the bytes its parser should see.
class Dissector {
public:
    Dissector(ByteSpan frame, Language language) : frame_(frame), language_(language) {}

    std::vector<DetailNode> run() && {
        ethernet();
        return std::move(nodes_);
    }

private:
    template <typename... Args>
    [[nodiscard]] std::string tr(Text id, const Args&... args) const {
        return translate(id, language_, args...);
    }

    // Every node goes through here, so no range can point outside the frame
    // even if an offset computed below were wrong.
    [[nodiscard]] DetailNode node(std::string text, std::size_t offset,
                                  std::size_t length) const {
        offset = std::min(offset, frame_.size());
        length = std::min(length, frame_.size() - offset);
        return DetailNode{.text = std::move(text), .offset = offset, .length = length};
    }

    void add_field(DetailNode& layer, std::string text, std::size_t offset,
                   std::size_t length) const {
        layer.children.push_back(node(std::move(text), offset, length));
    }

    void add_malformed(Layer layer, ParseError error, std::size_t offset, std::size_t length) {
        nodes_.push_back(node(
            tr(Text::Malformed, layer_name(layer), parse_error_text(error, language_)), offset,
            length));
    }

    void add_data(std::size_t offset, std::size_t length) {
        if (length != 0) {
            nodes_.push_back(node(tr(Text::FieldData, length), offset, length));
        }
    }

    void ethernet() {
        const auto frame = parse_ethernet(frame_);
        if (!frame) {
            add_malformed(Layer::Ethernet, frame.error(), 0, frame_.size());
            return;
        }
        const EthernetHeader& h = frame->header;
        const std::size_t header_size = frame_.size() - frame->payload.size();

        DetailNode layer = node(tr(Text::LayerEthernet, to_string(h.source),
                                   to_string(h.destination)),
                                0, header_size);
        add_field(layer, tr(Text::FieldDestination, to_string(h.destination)), 0, 6);
        add_field(layer, tr(Text::FieldSource, to_string(h.source)), 6, 6);
        // With an 802.1Q tag, the tag control field (whose low 12 bits are the
        // VLAN ID) and the inner type follow the 0x8100 marker.
        std::size_t type_offset = 12;
        if (h.vlan_id) {
            add_field(layer, tr(Text::FieldVlanId, *h.vlan_id), 14, 2);
            type_offset = 16;
        }
        add_field(layer, tr(Text::FieldEtherType, ether_type_label(h.ether_type)), type_offset,
                  2);
        nodes_.push_back(std::move(layer));

        if (h.ether_type == ether_type::ipv4) {
            ipv4(header_size, frame->payload);
        } else {
            add_data(header_size, frame->payload.size());
        }
    }

    void ipv4(std::size_t start, ByteSpan data) {
        const auto packet = parse_ipv4(data);
        if (!packet) {
            add_malformed(Layer::Ipv4, packet.error(), start, data.size());
            return;
        }
        const Ipv4Header& h = packet->header;

        DetailNode layer = node(tr(Text::LayerIpv4, to_string(h.source),
                                   to_string(h.destination)),
                                start, h.header_length);
        // Version and header length share the first byte.
        add_field(layer, tr(Text::FieldVersion, 4), start, 1);
        add_field(layer, tr(Text::FieldHeaderLength, h.header_length), start, 1);
        add_field(layer, tr(Text::FieldDscpEcn, h.dscp_ecn), start + 1, 1);
        add_field(layer,
                  packet->length_from_capture ? tr(Text::FieldTotalLengthFromCapture)
                                              : tr(Text::FieldTotalLength, h.total_length),
                  start + 2, 2);
        add_field(layer, tr(Text::FieldIdentification, h.identification, h.identification),
                  start + 4, 2);
        // Flags and fragment offset share a 16-bit word.
        add_field(layer, tr(Text::FieldIpFlags, ip_flags(h)), start + 6, 2);
        add_field(layer, tr(Text::FieldFragmentOffset, h.fragment_offset * 8), start + 6, 2);
        add_field(layer, tr(Text::FieldTtl, h.ttl), start + 8, 1);
        add_field(layer, tr(Text::FieldProtocol, ip_protocol_label(h.protocol)), start + 9, 1);
        add_field(layer, tr(Text::FieldChecksum, h.checksum), start + 10, 2);
        add_field(layer, tr(Text::FieldSource, to_string(h.source)), start + 12, 4);
        add_field(layer, tr(Text::FieldDestination, to_string(h.destination)), start + 16, 4);
        if (h.header_length > ipv4_min_header_size) {
            const std::size_t options = h.header_length - ipv4_min_header_size;
            add_field(layer, tr(Text::FieldOptions, options), start + ipv4_min_header_size,
                      options);
        }
        nodes_.push_back(std::move(layer));

        const std::size_t payload_start = start + h.header_length;
        bool truncated = packet->truncated;
        // Later fragments start in the middle of the transport payload.
        if (h.is_first_fragment()) {
            truncated = transport(h.protocol, payload_start, packet->payload) || truncated;
        } else {
            add_data(payload_start, packet->payload.size());
        }

        // Bytes after total_length: Ethernet pads frames to 60 bytes.
        const std::size_t end = payload_start + packet->payload.size();
        if (end < frame_.size()) {
            const std::size_t padding = frame_.size() - end;
            nodes_.push_back(node(tr(Text::FieldPadding, padding), end, padding));
        }
        if (truncated) {
            nodes_.push_back(node(std::string(text(Text::Truncated, language_)), frame_.size(), 0));
        }
    }

    [[nodiscard]] std::string ip_flags(const Ipv4Header& h) const {
        if (h.dont_fragment && h.more_fragments) {
            return "DF, MF";
        }
        if (h.dont_fragment) {
            return "DF";
        }
        if (h.more_fragments) {
            return "MF";
        }
        return std::string(text(Text::FlagsNone, language_));
    }

    // Returns true when the transport layer declares more bytes than were
    // captured.
    bool transport(std::uint8_t protocol, std::size_t start, ByteSpan data) {
        switch (protocol) {
        case ip_protocol::tcp: tcp(start, data); return false;
        case ip_protocol::udp: return udp(start, data);
        case ip_protocol::icmp: icmp(start, data); return false;
        default: add_data(start, data.size()); return false;
        }
    }

    void tcp(std::size_t start, ByteSpan data) {
        const auto segment = parse_tcp(data);
        if (!segment) {
            add_malformed(Layer::Tcp, segment.error(), start, data.size());
            return;
        }
        const TcpHeader& h = segment->header;

        DetailNode layer =
            node(tr(Text::LayerTcp, h.source_port, h.destination_port), start, h.header_length);
        add_field(layer, tr(Text::FieldSourcePort, h.source_port), start, 2);
        add_field(layer, tr(Text::FieldDestinationPort, h.destination_port), start + 2, 2);
        add_field(layer, tr(Text::FieldSequenceNumber, h.sequence_number), start + 4, 4);
        add_field(layer, tr(Text::FieldAcknowledgmentNumber, h.acknowledgment_number), start + 8,
                  4);
        add_field(layer, tr(Text::FieldHeaderLength, h.header_length), start + 12, 1);
        std::string flag_names = tcp_flags_to_string(h.flags);
        if (flag_names.empty()) {
            flag_names = text(Text::FlagsNone, language_);
        }
        add_field(layer, tr(Text::FieldTcpFlags, h.flags, flag_names), start + 13, 1);
        add_field(layer, tr(Text::FieldWindow, h.window), start + 14, 2);
        add_field(layer, tr(Text::FieldChecksum, h.checksum), start + 16, 2);
        add_field(layer, tr(Text::FieldUrgentPointer, h.urgent_pointer), start + 18, 2);
        if (h.header_length > tcp_min_header_size) {
            const std::size_t options = h.header_length - tcp_min_header_size;
            add_field(layer, tr(Text::FieldOptions, options), start + tcp_min_header_size,
                      options);
        }
        nodes_.push_back(std::move(layer));
        add_data(start + h.header_length, segment->payload.size());
    }

    bool udp(std::size_t start, ByteSpan data) {
        const auto datagram = parse_udp(data);
        if (!datagram) {
            add_malformed(Layer::Udp, datagram.error(), start, data.size());
            return false;
        }
        const UdpHeader& h = datagram->header;

        DetailNode layer =
            node(tr(Text::LayerUdp, h.source_port, h.destination_port), start, udp_header_size);
        add_field(layer, tr(Text::FieldSourcePort, h.source_port), start, 2);
        add_field(layer, tr(Text::FieldDestinationPort, h.destination_port), start + 2, 2);
        add_field(layer, tr(Text::FieldUdpLength, h.length), start + 4, 2);
        add_field(layer, tr(Text::FieldChecksum, h.checksum), start + 6, 2);
        nodes_.push_back(std::move(layer));
        add_data(start + udp_header_size, datagram->payload.size());
        return datagram->truncated;
    }

    void icmp(std::size_t start, ByteSpan data) {
        const auto message = parse_icmp(data);
        if (!message) {
            add_malformed(Layer::Icmp, message.error(), start, data.size());
            return;
        }
        const IcmpHeader& h = message->header;
        // Echo messages carry an identifier and a sequence number in the
        // first four bytes of the body.
        constexpr std::size_t echo_fields_size = 4;
        const std::size_t header_size =
            icmp_min_header_size + (h.echo ? echo_fields_size : 0);

        DetailNode layer = node(tr(Text::LayerIcmp), start, header_size);
        add_field(layer,
                  tr(Text::FieldIcmpType, h.type, icmp_type_description(h.type, h.code, language_)),
                  start, 1);
        add_field(layer, tr(Text::FieldIcmpCode, h.code), start + 1, 1);
        add_field(layer, tr(Text::FieldChecksum, h.checksum), start + 2, 2);
        if (h.echo) {
            add_field(layer, tr(Text::FieldIdentifier, h.echo->identifier), start + 4, 2);
            add_field(layer, tr(Text::FieldSequenceNumber, h.echo->sequence_number), start + 6, 2);
        }
        nodes_.push_back(std::move(layer));
        add_data(start + header_size, data.size() - header_size);
    }

    ByteSpan frame_;
    Language language_;
    std::vector<DetailNode> nodes_;
};

}  // namespace

std::vector<DetailNode> dissect(ByteSpan frame, Language language) {
    return Dissector(frame, language).run();
}

std::vector<std::string> detail_lines(const std::vector<DetailNode>& nodes) {
    std::vector<std::string> lines;
    const auto add = [&lines](const auto& self, const std::vector<DetailNode>& level,
                              std::size_t depth) -> void {
        for (const DetailNode& node : level) {
            lines.push_back(std::string(depth * 4, ' ') + node.text);
            self(self, node.children, depth + 1);
        }
    };
    add(add, nodes, 0);
    return lines;
}

}  // namespace husmo
