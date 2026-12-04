#include "husmo/ipv4.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

using namespace husmo;

namespace {

// 20-byte header + 4 payload bytes: TCP, 192.168.1.10 -> 8.8.8.8, DF set.
std::vector<std::uint8_t> valid_packet() {
    return {
        0x45, 0x00, 0x00, 0x18,  // version 4, IHL 5, total length 24
        0xab, 0xcd, 0x40, 0x00,  // id 0xabcd, DF, offset 0
        0x40, 0x06, 0x12, 0x34,  // TTL 64, TCP, checksum
        192,  168,  1,    10,    // source
        8,    8,    8,    8,     // destination
        0xde, 0xad, 0xbe, 0xef,  // payload
    };
}

}  // namespace

TEST(Ipv4, ParsesValidHeader) {
    const auto data = valid_packet();
    const auto packet = parse_ipv4(data);
    ASSERT_TRUE(packet);
    const Ipv4Header& h = packet->header;
    EXPECT_EQ(h.header_length, 20);
    EXPECT_EQ(h.total_length, 24);
    EXPECT_EQ(h.identification, 0xabcd);
    EXPECT_TRUE(h.dont_fragment);
    EXPECT_FALSE(h.more_fragments);
    EXPECT_FALSE(h.is_fragment());
    EXPECT_EQ(h.ttl, 64);
    EXPECT_EQ(h.protocol, ip_protocol::tcp);
    EXPECT_EQ(h.checksum, 0x1234);
    EXPECT_EQ(to_string(h.source), "192.168.1.10");
    EXPECT_EQ(to_string(h.destination), "8.8.8.8");
    ASSERT_EQ(packet->payload.size(), 4u);
    EXPECT_EQ(packet->payload[0], 0xde);
    EXPECT_FALSE(packet->truncated);
}

TEST(Ipv4, SkipsOptions) {
    auto data = valid_packet();
    data[0] = 0x46;  // IHL 6: 4 bytes of options
    data[3] = 0x1c;  // total length 28
    data.insert(data.begin() + 20, {0x01, 0x01, 0x01, 0x00});
    const auto packet = parse_ipv4(data);
    ASSERT_TRUE(packet);
    EXPECT_EQ(packet->header.header_length, 24);
    ASSERT_EQ(packet->payload.size(), 4u);
    EXPECT_EQ(packet->payload[0], 0xde);
}

TEST(Ipv4, ExcludesLinkLayerPadding) {
    auto data = valid_packet();
    data.insert(data.end(), 10, 0x00);  // Ethernet minimum-size padding
    const auto packet = parse_ipv4(data);
    ASSERT_TRUE(packet);
    EXPECT_EQ(packet->payload.size(), 4u);
    EXPECT_FALSE(packet->truncated);
}

TEST(Ipv4, TotalLengthBeyondCapturedDataIsTruncatedNotError) {
    auto data = valid_packet();
    data[2] = 0x05;  // total length 0x0518 = 1304
    const auto packet = parse_ipv4(data);
    ASSERT_TRUE(packet);
    EXPECT_TRUE(packet->truncated);
    EXPECT_EQ(packet->payload.size(), 4u);
}

TEST(Ipv4, RejectsShortInput) {
    const auto data = valid_packet();
    for (std::size_t size = 0; size < ipv4_min_header_size; ++size) {
        const auto packet = parse_ipv4(ByteSpan(data).first(size));
        ASSERT_FALSE(packet) << "size " << size;
        EXPECT_EQ(packet.error(), ParseError::Truncated);
    }
}

TEST(Ipv4, RejectsWrongVersion) {
    auto data = valid_packet();
    data[0] = 0x65;
    const auto packet = parse_ipv4(data);
    ASSERT_FALSE(packet);
    EXPECT_EQ(packet.error(), ParseError::InvalidVersion);
}

TEST(Ipv4, RejectsHeaderLengthBelowMinimum) {
    auto data = valid_packet();
    for (std::uint8_t ihl = 0; ihl < 5; ++ihl) {
        data[0] = static_cast<std::uint8_t>(0x40 | ihl);
        const auto packet = parse_ipv4(data);
        ASSERT_FALSE(packet) << "IHL " << int{ihl};
        EXPECT_EQ(packet.error(), ParseError::InvalidHeaderLength);
    }
}

TEST(Ipv4, RejectsHeaderLengthBeyondData) {
    auto data = valid_packet();
    data[0] = 0x4f;  // IHL 15 = 60 bytes, only 24 available
    const auto packet = parse_ipv4(data);
    ASSERT_FALSE(packet);
    EXPECT_EQ(packet.error(), ParseError::Truncated);
}

TEST(Ipv4, RejectsTotalLengthSmallerThanHeader) {
    auto data = valid_packet();
    data[2] = 0x00;
    data[3] = 0x13;  // 19 < 20
    const auto packet = parse_ipv4(data);
    ASSERT_FALSE(packet);
    EXPECT_EQ(packet.error(), ParseError::InvalidTotalLength);
}

TEST(Ipv4, ZeroTotalLengthMeansSegmentationOffload) {
    // Outgoing packets captured before the NIC splits them (TCP segmentation
    // offload) are larger than the MTU and carry a total length of 0.
    auto data = valid_packet();
    data[2] = 0x00;
    data[3] = 0x00;
    data.insert(data.end(), 3000, 0x11);
    const auto packet = parse_ipv4(data);
    ASSERT_TRUE(packet);
    EXPECT_TRUE(packet->length_from_capture);
    EXPECT_EQ(packet->payload.size(), 4u + 3000u);
    EXPECT_FALSE(packet->truncated);
}

TEST(Ipv4, HeaderOnlyPacketHasEmptyPayload) {
    auto data = valid_packet();
    data[3] = 0x14;  // total length 20
    const auto packet = parse_ipv4(data);
    ASSERT_TRUE(packet);
    EXPECT_TRUE(packet->payload.empty());
}

TEST(Ipv4, DecodesFragmentFields) {
    auto data = valid_packet();
    data[6] = 0x20;  // MF set
    data[7] = 0x00;
    auto packet = parse_ipv4(data);
    ASSERT_TRUE(packet);
    EXPECT_TRUE(packet->header.is_fragment());
    EXPECT_TRUE(packet->header.is_first_fragment());

    data[6] = 0x00;  // last fragment, offset 185 * 8 = 1480
    data[7] = 0xb9;
    packet = parse_ipv4(data);
    ASSERT_TRUE(packet);
    EXPECT_EQ(packet->header.fragment_offset, 185);
    EXPECT_TRUE(packet->header.is_fragment());
    EXPECT_FALSE(packet->header.is_first_fragment());
}
