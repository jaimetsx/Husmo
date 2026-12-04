#include "husmo/byte_reader.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cstdint>

using husmo::ByteReader;

TEST(ByteReader, ReadsBigAndLittleEndianIntegers) {
    constexpr std::array<std::uint8_t, 12> data{0x12, 0x34, 0x12, 0x34, 0x56, 0x78,
                                                0x34, 0x12, 0x78, 0x56, 0x34, 0x12};
    ByteReader reader(data);
    EXPECT_EQ(reader.read_u16_be(), 0x1234);
    EXPECT_EQ(reader.read_u32_be(), 0x12345678u);
    EXPECT_EQ(reader.read_u16_le(), 0x1234);
    EXPECT_EQ(reader.read_u32_le(), 0x12345678u);
    EXPECT_EQ(reader.remaining(), 0u);
}

TEST(ByteReader, FailedReadDoesNotAdvance) {
    constexpr std::array<std::uint8_t, 3> data{0x01, 0x02, 0x03};
    ByteReader reader(data);
    EXPECT_FALSE(reader.read_u32_be());
    EXPECT_EQ(reader.position(), 0u);
    EXPECT_FALSE(reader.read_bytes(4));
    EXPECT_FALSE(reader.skip(4));
    EXPECT_EQ(reader.position(), 0u);
    EXPECT_EQ(reader.read_u16_be(), 0x0102);
    EXPECT_EQ(reader.read_u8(), 0x03);
    EXPECT_FALSE(reader.read_u8());
}

TEST(ByteReader, EmptyInput) {
    ByteReader reader({});
    EXPECT_EQ(reader.remaining(), 0u);
    EXPECT_FALSE(reader.read_u8());
    EXPECT_TRUE(reader.skip(0));
    EXPECT_TRUE(reader.rest().empty());
}

TEST(ByteReader, ReadBytesAndRest) {
    constexpr std::array<std::uint8_t, 5> data{1, 2, 3, 4, 5};
    ByteReader reader(data);
    const auto first = reader.read_bytes(2);
    ASSERT_TRUE(first);
    EXPECT_EQ(first->size(), 2u);
    EXPECT_EQ((*first)[1], 2);
    EXPECT_TRUE(reader.skip(1));
    EXPECT_EQ(reader.rest().size(), 2u);
    EXPECT_EQ(reader.rest()[0], 4);
}
