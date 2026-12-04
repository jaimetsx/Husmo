#include "husmo/udp.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

using namespace husmo;

namespace {

// 8-byte header + 3 payload bytes: 5353 -> 53.
std::vector<std::uint8_t> valid_datagram() {
    return {
        0x14, 0xe9, 0x00, 0x35,  // ports 5353 -> 53
        0x00, 0x0b, 0x12, 0x34,  // length 11, checksum
        0x01, 0x02, 0x03,        // payload
    };
}

}  // namespace

TEST(Udp, ParsesValidHeader) {
    const auto data = valid_datagram();
    const auto datagram = parse_udp(data);
    ASSERT_TRUE(datagram);
    EXPECT_EQ(datagram->header.source_port, 5353);
    EXPECT_EQ(datagram->header.destination_port, 53);
    EXPECT_EQ(datagram->header.length, 11);
    EXPECT_EQ(datagram->header.checksum, 0x1234);
    EXPECT_EQ(datagram->payload.size(), 3u);
    EXPECT_FALSE(datagram->truncated);
}

TEST(Udp, LengthBeyondDataIsTruncatedNotError) {
    auto data = valid_datagram();
    data[5] = 0xff;  // length 255
    const auto datagram = parse_udp(data);
    ASSERT_TRUE(datagram);
    EXPECT_TRUE(datagram->truncated);
    EXPECT_EQ(datagram->payload.size(), 3u);
}

TEST(Udp, PayloadIsLimitedToDeclaredLength) {
    auto data = valid_datagram();
    data[5] = 0x09;  // length 9: one payload byte, the rest is padding
    const auto datagram = parse_udp(data);
    ASSERT_TRUE(datagram);
    EXPECT_EQ(datagram->payload.size(), 1u);
    EXPECT_FALSE(datagram->truncated);
}

TEST(Udp, RejectsShortInput) {
    const auto data = valid_datagram();
    for (std::size_t size = 0; size < udp_header_size; ++size) {
        const auto datagram = parse_udp(ByteSpan(data).first(size));
        ASSERT_FALSE(datagram) << "size " << size;
        EXPECT_EQ(datagram.error(), ParseError::Truncated);
    }
}

TEST(Udp, RejectsLengthSmallerThanHeader) {
    auto data = valid_datagram();
    for (std::uint8_t length = 0; length < udp_header_size; ++length) {
        data[5] = length;
        const auto datagram = parse_udp(data);
        ASSERT_FALSE(datagram) << "length " << int{length};
        EXPECT_EQ(datagram.error(), ParseError::InvalidTotalLength);
    }
}
