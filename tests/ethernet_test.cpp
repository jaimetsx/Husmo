#include "husmo/ethernet.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

using namespace husmo;

namespace {

const std::vector<std::uint8_t> ipv4_frame{
    0xff, 0xff, 0xff, 0xff, 0xff, 0xff,  // destination
    0x00, 0x11, 0x22, 0x33, 0x44, 0x55,  // source
    0x08, 0x00,                          // IPv4
    0xaa, 0xbb, 0xcc,                    // payload
};

const std::vector<std::uint8_t> vlan_frame{
    0x00, 0x11, 0x22, 0x33, 0x44, 0x55,  // destination
    0x66, 0x77, 0x88, 0x99, 0xaa, 0xbb,  // source
    0x81, 0x00,                          // 802.1Q
    0x20, 0x64,                          // priority 1, VLAN 100
    0x86, 0xdd,                          // IPv6
    0x01,                                // payload
};

}  // namespace

TEST(Ethernet, ParsesHeaderAndPayload) {
    const auto frame = parse_ethernet(ipv4_frame);
    ASSERT_TRUE(frame);
    EXPECT_EQ(frame->header.destination, (MacAddress{0xff, 0xff, 0xff, 0xff, 0xff, 0xff}));
    EXPECT_EQ(frame->header.source, (MacAddress{0x00, 0x11, 0x22, 0x33, 0x44, 0x55}));
    EXPECT_EQ(frame->header.ether_type, ether_type::ipv4);
    EXPECT_FALSE(frame->header.vlan_id);
    ASSERT_EQ(frame->payload.size(), 3u);
    EXPECT_EQ(frame->payload[0], 0xaa);
}

TEST(Ethernet, HeaderWithoutPayloadIsValid) {
    const std::vector<std::uint8_t> data(ipv4_frame.begin(), ipv4_frame.begin() + 14);
    const auto frame = parse_ethernet(data);
    ASSERT_TRUE(frame);
    EXPECT_TRUE(frame->payload.empty());
}

TEST(Ethernet, ParsesVlanTag) {
    const auto frame = parse_ethernet(vlan_frame);
    ASSERT_TRUE(frame);
    EXPECT_EQ(frame->header.vlan_id, 100);
    EXPECT_EQ(frame->header.ether_type, ether_type::ipv6);
    EXPECT_EQ(frame->payload.size(), 1u);
}

TEST(Ethernet, EveryTruncationIsRejected) {
    for (std::size_t size = 0; size < ethernet_header_size; ++size) {
        const auto frame = parse_ethernet(ByteSpan(ipv4_frame).first(size));
        ASSERT_FALSE(frame) << "size " << size;
        EXPECT_EQ(frame.error(), ParseError::Truncated);
    }
}

TEST(Ethernet, TruncatedVlanTagIsRejected) {
    for (std::size_t size = ethernet_header_size; size < ethernet_header_size + vlan_tag_size;
         ++size) {
        const auto frame = parse_ethernet(ByteSpan(vlan_frame).first(size));
        ASSERT_FALSE(frame) << "size " << size;
        EXPECT_EQ(frame.error(), ParseError::Truncated);
    }
}

TEST(Ethernet, MacAddressToString) {
    EXPECT_EQ(to_string(MacAddress{0x00, 0x1a, 0x2b, 0xc3, 0xd4, 0xff}), "00:1a:2b:c3:d4:ff");
}
