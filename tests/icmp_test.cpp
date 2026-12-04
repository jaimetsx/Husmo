#include "husmo/icmp.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

using namespace husmo;

TEST(Icmp, ParsesEchoRequest) {
    const std::vector<std::uint8_t> data{
        0x08, 0x00, 0xf7, 0xfd,  // echo request, code 0, checksum
        0x00, 0x01, 0x00, 0x02,  // identifier 1, sequence 2
        0x61, 0x62,              // data
    };
    const auto message = parse_icmp(data);
    ASSERT_TRUE(message);
    EXPECT_EQ(message->header.type, icmp_type::echo_request);
    EXPECT_EQ(message->header.code, 0);
    EXPECT_EQ(message->header.checksum, 0xf7fd);
    ASSERT_TRUE(message->header.echo);
    EXPECT_EQ(message->header.echo->identifier, 1);
    EXPECT_EQ(message->header.echo->sequence_number, 2);
    EXPECT_EQ(message->body.size(), 6u);
}

TEST(Icmp, EchoWithoutIdentifierFieldsIsStillValid) {
    const std::vector<std::uint8_t> data{0x00, 0x00, 0x00, 0x00, 0x00, 0x01};
    const auto message = parse_icmp(data);
    ASSERT_TRUE(message);
    EXPECT_EQ(message->header.type, icmp_type::echo_reply);
    EXPECT_FALSE(message->header.echo);
}

TEST(Icmp, NonEchoMessageHasNoEchoFields) {
    const std::vector<std::uint8_t> data{0x03, 0x03, 0x12, 0x34, 0x00, 0x00, 0x00, 0x00};
    const auto message = parse_icmp(data);
    ASSERT_TRUE(message);
    EXPECT_EQ(message->header.type, icmp_type::destination_unreachable);
    EXPECT_EQ(message->header.code, 3);
    EXPECT_FALSE(message->header.echo);
    EXPECT_EQ(message->body.size(), 4u);
}

TEST(Icmp, RejectsShortInput) {
    const std::vector<std::uint8_t> data{0x08, 0x00, 0x00, 0x00};
    for (std::size_t size = 0; size < icmp_min_header_size; ++size) {
        const auto message = parse_icmp(ByteSpan(data).first(size));
        ASSERT_FALSE(message) << "size " << size;
        EXPECT_EQ(message.error(), ParseError::Truncated);
    }
}
