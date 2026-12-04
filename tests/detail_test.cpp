#include "husmo/detail.hpp"
#include "husmo/udp.hpp"

#include "support/packet_builder.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <random>
#include <string>
#include <string_view>
#include <vector>

using namespace husmo;
using namespace husmo::test;

namespace {

constexpr std::size_t ip_start = ethernet_header_size;               // 14
constexpr std::size_t transport_start = ip_start + ipv4_min_header_size;  // 34

std::vector<DetailNode> english(const Bytes& frame) {
    return dissect(frame, Language::English);
}

// The child whose text starts with `prefix`; fails the test if there is none.
const DetailNode& child(const DetailNode& node, std::string_view prefix) {
    for (const DetailNode& c : node.children) {
        if (c.text.starts_with(prefix)) {
            return c;
        }
    }
    ADD_FAILURE() << "no child starting with \"" << prefix << "\" in \"" << node.text << '"';
    static const DetailNode none;
    return none;
}

void expect_range(const DetailNode& node, std::size_t offset, std::size_t length) {
    EXPECT_EQ(node.offset, offset) << node.text;
    EXPECT_EQ(node.length, length) << node.text;
}

// Every node, at any depth, must describe bytes inside the frame.
void expect_within(const std::vector<DetailNode>& nodes, std::size_t frame_size) {
    for (const DetailNode& node : nodes) {
        EXPECT_LE(node.offset, frame_size) << node.text;
        EXPECT_LE(node.length, frame_size - std::min(node.offset, frame_size)) << node.text;
        EXPECT_FALSE(node.text.empty());
        expect_within(node.children, frame_size);
    }
}

}  // namespace

TEST(Detail, TcpFrameHasOneNodePerLayer) {
    const auto nodes = english(tcp_frame());
    ASSERT_EQ(nodes.size(), 3u);
    EXPECT_EQ(nodes[0].text, "Ethernet II, Src: 02:00:00:00:00:01, Dst: 02:00:00:00:00:02");
    expect_range(nodes[0], 0, ethernet_header_size);
    EXPECT_EQ(nodes[1].text, "Internet Protocol Version 4, Src: 192.168.1.10, Dst: 93.184.216.34");
    expect_range(nodes[1], ip_start, ipv4_min_header_size);
    EXPECT_EQ(nodes[2].text, "Transmission Control Protocol, Src Port: 51234, Dst Port: 443");
    expect_range(nodes[2], transport_start, tcp_min_header_size);
}

TEST(Detail, EthernetFieldsPointAtTheirBytes) {
    const DetailNode eth = english(tcp_frame()).at(0);
    const DetailNode& destination = child(eth, "Destination");
    EXPECT_EQ(destination.text, "Destination: 02:00:00:00:00:02");
    expect_range(destination, 0, 6);
    expect_range(child(eth, "Source: 02:00:00:00:00:01"), 6, 6);
    const DetailNode& type = child(eth, "Type");
    EXPECT_EQ(type.text, "Type: IPv4 (0x0800)");
    expect_range(type, 12, 2);
}

TEST(Detail, Ipv4FieldsPointAtTheirBytes) {
    const DetailNode ip = english(tcp_frame()).at(1);
    expect_range(child(ip, "Version: 4"), ip_start, 1);
    expect_range(child(ip, "Header length: 20 bytes"), ip_start, 1);
    expect_range(child(ip, "Differentiated services: 0x00"), ip_start + 1, 1);
    expect_range(child(ip, "Total length: 40"), ip_start + 2, 2);
    expect_range(child(ip, "Identification: 0x1c46 (7238)"), ip_start + 4, 2);
    expect_range(child(ip, "Flags: DF"), ip_start + 6, 2);
    expect_range(child(ip, "Fragment offset: 0 bytes"), ip_start + 6, 2);
    expect_range(child(ip, "Time to live: 64"), ip_start + 8, 1);
    expect_range(child(ip, "Protocol: TCP (6)"), ip_start + 9, 1);
    expect_range(child(ip, "Checksum: 0x"), ip_start + 10, 2);
    expect_range(child(ip, "Source: 192.168.1.10"), ip_start + 12, 4);
    expect_range(child(ip, "Destination: 93.184.216.34"), ip_start + 16, 4);
}

TEST(Detail, TcpFieldsPointAtTheirBytes) {
    const DetailNode tcp =
        english(tcp_frame({}, {.acknowledgment_number = 77, .flags = tcp_flag::syn | tcp_flag::ack}))
            .at(2);
    expect_range(child(tcp, "Source port: 51234"), transport_start, 2);
    expect_range(child(tcp, "Destination port: 443"), transport_start + 2, 2);
    expect_range(child(tcp, "Sequence number: 1000"), transport_start + 4, 4);
    expect_range(child(tcp, "Acknowledgment number: 77"), transport_start + 8, 4);
    expect_range(child(tcp, "Header length: 20 bytes"), transport_start + 12, 1);
    expect_range(child(tcp, "Flags: 0x12 (SYN, ACK)"), transport_start + 13, 1);
    expect_range(child(tcp, "Window: 64240"), transport_start + 14, 2);
    expect_range(child(tcp, "Checksum: 0x"), transport_start + 16, 2);
    expect_range(child(tcp, "Urgent pointer: 0"), transport_start + 18, 2);
}

TEST(Detail, TcpPayloadBecomesDataNode) {
    const auto nodes = english(tcp_frame({}, {}, Bytes(5, 0x61)));
    ASSERT_EQ(nodes.size(), 4u);
    EXPECT_EQ(nodes[3].text, "Data: 5 bytes");
    expect_range(nodes[3], transport_start + tcp_min_header_size, 5);
}

TEST(Detail, UdpFieldsPointAtTheirBytes) {
    const auto nodes = english(udp_frame({}, 1234, 53, Bytes{1, 2, 3}));
    ASSERT_EQ(nodes.size(), 4u);
    EXPECT_EQ(nodes[2].text, "User Datagram Protocol, Src Port: 1234, Dst Port: 53");
    expect_range(nodes[2], transport_start, udp_header_size);
    expect_range(child(nodes[2], "Source port: 1234"), transport_start, 2);
    expect_range(child(nodes[2], "Destination port: 53"), transport_start + 2, 2);
    expect_range(child(nodes[2], "Length: 11"), transport_start + 4, 2);
    expect_range(child(nodes[2], "Checksum: 0x"), transport_start + 6, 2);
    expect_range(nodes[3], transport_start + udp_header_size, 3);
}

TEST(Detail, IcmpEchoFieldsPointAtTheirBytes) {
    const auto nodes = english(icmp_frame({}, icmp_type::echo_request, 7, 9));
    ASSERT_EQ(nodes.size(), 3u);
    const DetailNode& icmp = nodes[2];
    EXPECT_EQ(icmp.text, "Internet Control Message Protocol");
    expect_range(icmp, transport_start, 8);
    expect_range(child(icmp, "Type: 8 (echo request)"), transport_start, 1);
    expect_range(child(icmp, "Code: 0"), transport_start + 1, 1);
    expect_range(child(icmp, "Checksum: 0x"), transport_start + 2, 2);
    expect_range(child(icmp, "Identifier: 7"), transport_start + 4, 2);
    expect_range(child(icmp, "Sequence number: 9"), transport_start + 6, 2);
}

TEST(Detail, NonEchoIcmpBodyBecomesData) {
    Bytes body{icmp_type::destination_unreachable, 3, 0, 0};
    body.resize(body.size() + 28, 0x00);  // unused field plus part of the original datagram
    const auto nodes = english(ethernet(ether_type::ipv4, ipv4({}, ip_protocol::icmp, body)));
    ASSERT_EQ(nodes.size(), 4u);
    expect_range(nodes[2], transport_start, icmp_min_header_size);
    EXPECT_EQ(child(nodes[2], "Type").text, "Type: 3 (destination unreachable)");
    EXPECT_EQ(nodes[3].text, "Data: 28 bytes");
}

TEST(Detail, EthernetPaddingIsShown) {
    auto frame = udp_frame();  // 42 bytes
    frame.resize(60, 0x00);    // padded to the Ethernet minimum
    const auto nodes = english(frame);
    ASSERT_EQ(nodes.size(), 4u);
    EXPECT_EQ(nodes[3].text, "Padding: 18 bytes");
    expect_range(nodes[3], 42, 18);
}

TEST(Detail, Ipv4OptionsAreShown) {
    Bytes ip = ipv4({}, 47, Bytes(4, 0x00));
    ip[0] = 0x46;  // 24-byte header
    ip[3] = static_cast<std::uint8_t>(ip[3] + 4);
    ip.insert(ip.begin() + 20, {0x01, 0x01, 0x01, 0x00});  // NOP, NOP, NOP, end
    const auto nodes = english(ethernet(ether_type::ipv4, ip));
    ASSERT_EQ(nodes.size(), 3u);
    expect_range(nodes[1], ip_start, 24);
    expect_range(child(nodes[1], "Options: 4 bytes"), ip_start + 20, 4);
    EXPECT_EQ(child(nodes[1], "Protocol").text, "Protocol: 47");
    expect_range(nodes[2], ip_start + 24, 4);  // data of the unknown protocol
}

TEST(Detail, VlanTagShiftsTheLayersBelow) {
    Bytes frame{0x02, 0, 0, 0, 0, 0x02, 0x02, 0, 0, 0, 0, 0x01, 0x81, 0x00, 0x00, 0x0a, 0x08, 0x00};
    const Bytes ip = ipv4({}, ip_protocol::icmp, icmp_echo(8, 1, 1, {}));
    frame.insert(frame.end(), ip.begin(), ip.end());
    const auto nodes = english(frame);
    ASSERT_EQ(nodes.size(), 3u);
    expect_range(nodes[0], 0, ethernet_header_size + vlan_tag_size);
    expect_range(child(nodes[0], "VLAN ID: 10"), 14, 2);
    expect_range(child(nodes[0], "Type: IPv4"), 16, 2);
    expect_range(nodes[1], 18, ipv4_min_header_size);
}

TEST(Detail, UnsupportedEtherTypeBecomesData) {
    const auto nodes = english(ethernet(ether_type::arp, Bytes(28, 0x00)));
    ASSERT_EQ(nodes.size(), 2u);
    EXPECT_EQ(child(nodes[0], "Type").text, "Type: ARP (0x0806)");
    EXPECT_EQ(nodes[1].text, "Data: 28 bytes");
    expect_range(nodes[1], ethernet_header_size, 28);
}

TEST(Detail, LaterFragmentIsData) {
    const auto nodes = english(
        ethernet(ether_type::ipv4, ipv4({.more_fragments = true, .fragment_offset = 185},
                                        ip_protocol::tcp, Bytes(24, 0x00))));
    ASSERT_EQ(nodes.size(), 3u);
    EXPECT_TRUE(child(nodes[1], "Flags").text == "Flags: MF");
    EXPECT_TRUE(child(nodes[1], "Fragment offset").text == "Fragment offset: 1480 bytes");
    EXPECT_EQ(nodes[2].text, "Data: 24 bytes");
}

TEST(Detail, TruncatedEthernetIsMalformed) {
    const auto nodes = english(Bytes(10, 0xff));
    ASSERT_EQ(nodes.size(), 1u);
    EXPECT_EQ(nodes[0].text, "malformed Ethernet: truncated");
    expect_range(nodes[0], 0, 10);
}

TEST(Detail, MalformedTcpKeepsTheLayersAbove) {
    auto frame = tcp_frame();
    frame[transport_start + 12] = 0x20;  // data offset 2
    const auto nodes = english(frame);
    ASSERT_EQ(nodes.size(), 3u);
    EXPECT_TRUE(nodes[1].text.starts_with("Internet Protocol Version 4"));
    EXPECT_EQ(nodes[2].text, "malformed TCP: invalid header length");
    expect_range(nodes[2], transport_start, tcp_min_header_size);
}

TEST(Detail, TruncatedCaptureIsNoted) {
    auto frame = udp_frame({}, 1, 2, Bytes(100, 0xab));
    frame.resize(frame.size() - 50);
    const auto nodes = english(frame);
    ASSERT_FALSE(nodes.empty());
    EXPECT_EQ(nodes.back().text, "truncated");
    expect_range(nodes.back(), frame.size(), 0);
    EXPECT_EQ(nodes[nodes.size() - 2].text, "Data: 50 bytes");
}

TEST(Detail, ZeroTotalLengthIsExplained) {
    auto frame = tcp_frame({}, {}, Bytes(10, 0x42));
    frame[ip_start + 2] = 0x00;
    frame[ip_start + 3] = 0x00;
    const auto nodes = english(frame);
    ASSERT_EQ(nodes.size(), 4u);
    EXPECT_EQ(child(nodes[1], "Total length").text,
              "Total length: 0 (the captured length is used)");
    EXPECT_EQ(nodes[3].text, "Data: 10 bytes");
}

TEST(Detail, SpanishTexts) {
    const auto nodes = dissect(tcp_frame(), Language::Spanish);
    ASSERT_EQ(nodes.size(), 3u);
    EXPECT_EQ(nodes[0].text, "Ethernet II, origen: 02:00:00:00:00:01, destino: 02:00:00:00:00:02");
    EXPECT_EQ(child(nodes[0], "Destino").text, "Destino: 02:00:00:00:00:02");
    EXPECT_EQ(child(nodes[1], "Tiempo de vida").text, "Tiempo de vida: 64");
    EXPECT_TRUE(nodes[2].text.starts_with("Protocolo de control de transmisión"));
}

TEST(Detail, EveryPrefixOfAFrameStaysWithinIt) {
    const auto frame = tcp_frame({}, {}, Bytes(30, 0x55));
    for (std::size_t size = 0; size <= frame.size(); ++size) {
        const Bytes prefix(frame.begin(), frame.begin() + static_cast<std::ptrdiff_t>(size));
        SCOPED_TRACE(size);
        expect_within(dissect(prefix, Language::English), size);
    }
}

TEST(Detail, RandomBytesStayWithinTheFrame) {
    std::mt19937 random(1234);
    std::uniform_int_distribution<int> byte(0, 255);
    for (int round = 0; round < 2000; ++round) {
        Bytes frame = tcp_frame();
        // Keep the IPv4 EtherType so the deeper parsers are exercised.
        for (std::size_t i = ip_start; i < frame.size(); ++i) {
            if (byte(random) < 32) {
                frame[i] = static_cast<std::uint8_t>(byte(random));
            }
        }
        frame.resize(static_cast<std::size_t>(byte(random)) % (frame.size() + 1));
        SCOPED_TRACE(round);
        expect_within(dissect(frame, Language::English), frame.size());
    }
}

TEST(DetailLines, IndentChildrenUnderTheirLayer) {
    const std::vector<DetailNode> nodes{
        {.text = "Layer A", .children = {{.text = "Field 1"}, {.text = "Field 2"}}},
        {.text = "Layer B"},
    };
    const std::vector<std::string> expected{"Layer A", "    Field 1", "    Field 2", "Layer B"};
    EXPECT_EQ(detail_lines(nodes), expected);
}

TEST(DetailLines, DeeperLevelsIndentFurther) {
    const std::vector<DetailNode> nodes{
        {.text = "A", .children = {{.text = "B", .children = {{.text = "C"}}}}},
    };
    const std::vector<std::string> expected{"A", "    B", "        C"};
    EXPECT_EQ(detail_lines(nodes), expected);
}
