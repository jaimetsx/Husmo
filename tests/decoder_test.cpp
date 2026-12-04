#include "husmo/decoder.hpp"

#include "support/packet_builder.hpp"

#include <gtest/gtest.h>

using namespace husmo;
using namespace husmo::test;

TEST(Decoder, DecodesTcpPacket) {
    const auto frame = tcp_frame({}, {.flags = tcp_flag::syn | tcp_flag::ack});
    const DecodedPacket packet = decode_ethernet(frame);
    ASSERT_TRUE(packet.ethernet);
    ASSERT_TRUE(packet.ipv4);
    const auto* tcp = std::get_if<TcpHeader>(&packet.transport);
    ASSERT_NE(tcp, nullptr);
    EXPECT_EQ(tcp->source_port, 51234);
    EXPECT_EQ(tcp->destination_port, 443);
    EXPECT_EQ(tcp->flags, tcp_flag::syn | tcp_flag::ack);
    EXPECT_FALSE(packet.failure);
    EXPECT_FALSE(packet.truncated);
}

TEST(Decoder, DecodesUdpPacket) {
    const Bytes payload{1, 2, 3};
    const DecodedPacket packet = decode_ethernet(udp_frame({}, 1234, 53, payload));
    const auto* udp = std::get_if<UdpHeader>(&packet.transport);
    ASSERT_NE(udp, nullptr);
    EXPECT_EQ(udp->source_port, 1234);
    EXPECT_EQ(udp->length, 11);
    EXPECT_FALSE(packet.failure);
}

TEST(Decoder, DecodesIcmpPacket) {
    const DecodedPacket packet = decode_ethernet(icmp_frame({}, icmp_type::echo_reply, 7, 9));
    const auto* icmp = std::get_if<IcmpHeader>(&packet.transport);
    ASSERT_NE(icmp, nullptr);
    EXPECT_EQ(icmp->type, icmp_type::echo_reply);
    ASSERT_TRUE(icmp->echo);
    EXPECT_EQ(icmp->echo->sequence_number, 9);
}

TEST(Decoder, BuilderProducesValidChecksums) {
    const auto frame = tcp_frame();
    const ByteSpan ip_header = ByteSpan(frame).subspan(ethernet_header_size, ipv4_min_header_size);
    EXPECT_EQ(internet_checksum(ip_header), 0);
}

TEST(Decoder, UnsupportedEtherTypeStopsAtEthernet) {
    const Bytes arp_body(28, 0x00);
    const DecodedPacket packet = decode_ethernet(ethernet(ether_type::arp, arp_body));
    ASSERT_TRUE(packet.ethernet);
    EXPECT_EQ(packet.ethernet->ether_type, ether_type::arp);
    EXPECT_FALSE(packet.ipv4);
    EXPECT_TRUE(std::holds_alternative<std::monostate>(packet.transport));
    EXPECT_FALSE(packet.failure);
}

TEST(Decoder, UnsupportedIpProtocolStopsAtIpv4) {
    const Bytes gre_body(4, 0x00);
    const DecodedPacket packet =
        decode_ethernet(ethernet(ether_type::ipv4, ipv4({}, 47, gre_body)));
    ASSERT_TRUE(packet.ipv4);
    EXPECT_EQ(packet.ipv4->protocol, 47);
    EXPECT_TRUE(std::holds_alternative<std::monostate>(packet.transport));
    EXPECT_FALSE(packet.failure);
}

TEST(Decoder, LaterFragmentsAreNotParsedAsTransport) {
    // The payload of a non-first fragment is not a TCP header, even if it
    // happens to look like one.
    const DecodedPacket packet =
        decode_ethernet(ethernet(ether_type::ipv4, ipv4({.fragment_offset = 185}, ip_protocol::tcp,
                                                       tcp({}, {}, {}))));
    ASSERT_TRUE(packet.ipv4);
    EXPECT_TRUE(std::holds_alternative<std::monostate>(packet.transport));
    EXPECT_FALSE(packet.failure);
}

TEST(Decoder, MalformedEthernet) {
    const Bytes data(10, 0xff);
    const DecodedPacket packet = decode_ethernet(data);
    EXPECT_FALSE(packet.ethernet);
    ASSERT_TRUE(packet.failure);
    EXPECT_EQ(packet.failure->layer, Layer::Ethernet);
    EXPECT_EQ(packet.failure->error, ParseError::Truncated);
}

TEST(Decoder, MalformedIpv4) {
    auto frame = tcp_frame();
    frame[ethernet_header_size] = 0x65;  // version 6 inside an IPv4 EtherType
    const DecodedPacket packet = decode_ethernet(frame);
    ASSERT_TRUE(packet.ethernet);
    EXPECT_FALSE(packet.ipv4);
    ASSERT_TRUE(packet.failure);
    EXPECT_EQ(packet.failure->layer, Layer::Ipv4);
    EXPECT_EQ(packet.failure->error, ParseError::InvalidVersion);
}

TEST(Decoder, MalformedTcp) {
    auto frame = tcp_frame();
    frame[ethernet_header_size + ipv4_min_header_size + 12] = 0x20;  // data offset 2
    const DecodedPacket packet = decode_ethernet(frame);
    ASSERT_TRUE(packet.ipv4);
    ASSERT_TRUE(packet.failure);
    EXPECT_EQ(packet.failure->layer, Layer::Tcp);
    EXPECT_EQ(packet.failure->error, ParseError::InvalidHeaderLength);
}

TEST(Decoder, TruncatedCaptureIsFlagged) {
    const Bytes payload(100, 0xab);
    auto frame = udp_frame({}, 1, 2, payload);
    frame.resize(frame.size() - 50);  // as if the snapshot length cut it
    const DecodedPacket packet = decode_ethernet(frame);
    EXPECT_TRUE(std::holds_alternative<UdpHeader>(packet.transport));
    EXPECT_TRUE(packet.truncated);
    EXPECT_FALSE(packet.failure);
}

TEST(Decoder, SegmentationOffloadPacketIsDecoded) {
    auto frame = tcp_frame({}, {.flags = tcp_flag::psh | tcp_flag::ack}, Bytes(20000, 0x42));
    frame[ethernet_header_size + 2] = 0x00;  // IPv4 total length 0
    frame[ethernet_header_size + 3] = 0x00;
    const DecodedPacket packet = decode_ethernet(frame);
    EXPECT_FALSE(packet.failure);
    EXPECT_TRUE(std::holds_alternative<TcpHeader>(packet.transport));
    EXPECT_FALSE(packet.truncated);
}

TEST(Decoder, VlanTaggedIpv4IsDecoded) {
    Bytes frame{0x02, 0, 0, 0, 0, 0x02, 0x02, 0, 0, 0, 0, 0x01, 0x81, 0x00, 0x00, 0x0a, 0x08, 0x00};
    const Bytes ip = ipv4({}, ip_protocol::icmp, icmp_echo(8, 1, 1, {}));
    frame.insert(frame.end(), ip.begin(), ip.end());
    const DecodedPacket packet = decode_ethernet(frame);
    ASSERT_TRUE(packet.ethernet);
    EXPECT_EQ(packet.ethernet->vlan_id, 10);
    EXPECT_TRUE(std::holds_alternative<IcmpHeader>(packet.transport));
}
