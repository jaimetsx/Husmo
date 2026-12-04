#include "husmo/tcp.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

using namespace husmo;

namespace {

// 20-byte header + 2 payload bytes: 51234 -> 443, SYN+ACK.
std::vector<std::uint8_t> valid_segment() {
    return {
        0xc8, 0x22, 0x01, 0xbb,  // ports 51234 -> 443
        0x00, 0x00, 0x00, 0x64,  // sequence 100
        0x00, 0x00, 0x00, 0xc8,  // acknowledgment 200
        0x50, 0x12, 0xff, 0xff,  // data offset 5, SYN+ACK, window 65535
        0xab, 0xcd, 0x00, 0x00,  // checksum, urgent pointer
        0x68, 0x69,              // payload
    };
}

}  // namespace

TEST(Tcp, ParsesValidHeader) {
    const auto data = valid_segment();
    const auto segment = parse_tcp(data);
    ASSERT_TRUE(segment);
    const TcpHeader& h = segment->header;
    EXPECT_EQ(h.source_port, 51234);
    EXPECT_EQ(h.destination_port, 443);
    EXPECT_EQ(h.sequence_number, 100u);
    EXPECT_EQ(h.acknowledgment_number, 200u);
    EXPECT_EQ(h.header_length, 20);
    EXPECT_EQ(h.flags, tcp_flag::syn | tcp_flag::ack);
    EXPECT_EQ(h.window, 65535);
    EXPECT_EQ(h.checksum, 0xabcd);
    ASSERT_EQ(segment->payload.size(), 2u);
    EXPECT_EQ(segment->payload[0], 0x68);
}

TEST(Tcp, SkipsOptions) {
    auto data = valid_segment();
    data[12] = 0x60;  // data offset 6
    data.insert(data.begin() + 20, {0x02, 0x04, 0x05, 0xb4});  // MSS 1460
    const auto segment = parse_tcp(data);
    ASSERT_TRUE(segment);
    EXPECT_EQ(segment->header.header_length, 24);
    ASSERT_EQ(segment->payload.size(), 2u);
    EXPECT_EQ(segment->payload[0], 0x68);
}

TEST(Tcp, RejectsShortInput) {
    const auto data = valid_segment();
    for (std::size_t size = 0; size < tcp_min_header_size; ++size) {
        const auto segment = parse_tcp(ByteSpan(data).first(size));
        ASSERT_FALSE(segment) << "size " << size;
        EXPECT_EQ(segment.error(), ParseError::Truncated);
    }
}

TEST(Tcp, RejectsDataOffsetBelowMinimum) {
    auto data = valid_segment();
    for (std::uint8_t offset = 0; offset < 5; ++offset) {
        data[12] = static_cast<std::uint8_t>(offset << 4);
        const auto segment = parse_tcp(data);
        ASSERT_FALSE(segment) << "offset " << int{offset};
        EXPECT_EQ(segment.error(), ParseError::InvalidHeaderLength);
    }
}

TEST(Tcp, RejectsDataOffsetBeyondData) {
    auto data = valid_segment();
    data[12] = 0xf0;  // 60 bytes of header, only 22 available
    const auto segment = parse_tcp(data);
    ASSERT_FALSE(segment);
    EXPECT_EQ(segment.error(), ParseError::Truncated);
}

TEST(Tcp, FlagsToString) {
    EXPECT_EQ(tcp_flags_to_string(0), "");
    EXPECT_EQ(tcp_flags_to_string(tcp_flag::syn), "SYN");
    EXPECT_EQ(tcp_flags_to_string(tcp_flag::syn | tcp_flag::ack), "SYN, ACK");
    EXPECT_EQ(tcp_flags_to_string(tcp_flag::fin | tcp_flag::psh | tcp_flag::ack),
              "FIN, PSH, ACK");
    EXPECT_EQ(tcp_flags_to_string(0xff), "FIN, SYN, RST, PSH, ACK, URG, ECE, CWR");
}
