#include "husmo/hex_dump.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <format>
#include <numeric>
#include <vector>

using namespace husmo;

namespace {

std::vector<std::uint8_t> sequence(std::size_t count, std::uint8_t first = 0) {
    std::vector<std::uint8_t> bytes(count);
    std::iota(bytes.begin(), bytes.end(), first);
    return bytes;
}

}  // namespace

TEST(HexDump, EmptyDataHasNoLines) {
    EXPECT_TRUE(hex_dump({}).empty());
}

TEST(HexDump, FullLineHasOffsetHexAndAscii) {
    const auto bytes = sequence(16, 0x41);  // 'A'..'P'
    const auto lines = hex_dump(bytes);
    ASSERT_EQ(lines.size(), 1u);
    EXPECT_EQ(lines[0],
              "0000  41 42 43 44 45 46 47 48  49 4a 4b 4c 4d 4e 4f 50  ABCDEFGHIJKLMNOP");
}

TEST(HexDump, NonPrintableBytesShowAsDots) {
    const std::vector<std::uint8_t> bytes{0x00, 0x1f, 0x20, 0x7e, 0x7f, 0xff};
    const auto lines = hex_dump(bytes);
    ASSERT_EQ(lines.size(), 1u);
    EXPECT_TRUE(lines[0].ends_with(".. ~.."));
}

TEST(HexDump, ShortLastLineKeepsAsciiAligned) {
    const auto bytes = sequence(20, 0x30);  // '0'...
    const auto lines = hex_dump(bytes);
    ASSERT_EQ(lines.size(), 2u);
    EXPECT_EQ(lines[1].substr(0, 18), "0010  40 41 42 43 ");
    const HexDumpLayout layout = hex_dump_layout(bytes.size());
    EXPECT_EQ(lines[0].find('0', layout.ascii_column(0)), layout.ascii_column(0));
    EXPECT_EQ(lines[1].substr(layout.ascii_column(0)), "@ABC");
}

TEST(HexDump, LayoutColumnsPointAtEachByte) {
    const auto bytes = sequence(16, 0xa0);
    const auto line = hex_dump(bytes).at(0);
    const HexDumpLayout layout = hex_dump_layout(bytes.size());
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        EXPECT_EQ(line.substr(layout.hex_column(i), 2), std::format("{:02x}", bytes[i])) << i;
        EXPECT_EQ(line[layout.ascii_column(i)], '.') << i;
    }
}

TEST(HexDump, OffsetWidensForLargeData) {
    const std::vector<std::uint8_t> bytes(0x10001, 0x00);
    EXPECT_EQ(hex_dump_layout(0x10000).offset_width, 4u);
    EXPECT_EQ(hex_dump_layout(bytes.size()).offset_width, 8u);
    const auto lines = hex_dump(bytes);
    ASSERT_EQ(lines.size(), 0x1001u);
    EXPECT_TRUE(lines.back().starts_with("00010000  00 "));
    EXPECT_EQ(lines.back().substr(hex_dump_layout(bytes.size()).hex_column(0), 2), "00");
}
