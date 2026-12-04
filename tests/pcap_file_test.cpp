#include "husmo/pcap_file.hpp"

#include "support/packet_builder.hpp"

#include <gtest/gtest.h>

#include <sstream>
#include <string>

using namespace husmo;
using namespace husmo::test;

namespace {

std::string bytes_to_string(const Bytes& bytes) {
    return {bytes.begin(), bytes.end()};
}

Result<PcapReader, PcapError> open_bytes(const Bytes& bytes) {
    return PcapReader::open(std::make_unique<std::istringstream>(bytes_to_string(bytes)));
}

// Little-endian, microsecond file header with the given link type.
Bytes file_header(std::uint32_t link = link_type::ethernet) {
    return {
        0xd4, 0xc3, 0xb2, 0xa1,  // magic
        0x02, 0x00, 0x04, 0x00,  // version 2.4
        0x00, 0x00, 0x00, 0x00,  // reserved
        0x00, 0x00, 0x00, 0x00,  // reserved
        0xff, 0xff, 0x00, 0x00,  // snap length 65535
        static_cast<std::uint8_t>(link), 0x00, 0x00, 0x00,
    };
}

// Little-endian record header.
Bytes record_header(std::uint32_t seconds, std::uint32_t fraction, std::uint32_t captured,
                    std::uint32_t original) {
    Bytes out;
    for (const std::uint32_t value : {seconds, fraction, captured, original}) {
        for (int shift = 0; shift < 32; shift += 8) {
            out.push_back(static_cast<std::uint8_t>(value >> shift));
        }
    }
    return out;
}

Bytes concat(Bytes a, const Bytes& b) {
    a.insert(a.end(), b.begin(), b.end());
    return a;
}

}  // namespace

TEST(PcapFile, WriteThenReadRoundTrip) {
    auto buffer = std::make_unique<std::ostringstream>();
    std::ostringstream* raw = buffer.get();
    auto writer = PcapWriter::create(std::move(buffer));
    ASSERT_TRUE(writer);

    const PacketRecord first = make_record(tcp_frame(), {.seconds = 1700000000, .nanoseconds = 123456000});
    PacketRecord second = make_record(udp_frame({}, 1, 2, Bytes(200, 7)), {.seconds = 1700000001});
    second.data.resize(64);  // snapshot length cut
    ASSERT_TRUE(writer->write(first));
    ASSERT_TRUE(writer->write(second));

    auto reader = PcapReader::open(std::make_unique<std::istringstream>(raw->str()));
    ASSERT_TRUE(reader);
    EXPECT_EQ(reader->snap_length(), pcap_max_record_length);
    EXPECT_FALSE(reader->nanosecond_precision());

    auto record = reader->next();
    ASSERT_TRUE(record);
    ASSERT_TRUE(record->has_value());
    EXPECT_EQ((*record)->timestamp.seconds, 1700000000);
    EXPECT_EQ((*record)->timestamp.nanoseconds, 123456000u);
    EXPECT_EQ((*record)->data, first.data);

    record = reader->next();
    ASSERT_TRUE(record && record->has_value());
    EXPECT_EQ((*record)->data.size(), 64u);
    EXPECT_EQ((*record)->original_length, second.original_length);

    record = reader->next();
    ASSERT_TRUE(record);
    EXPECT_FALSE(record->has_value()) << "expected a clean end of file";
}

TEST(PcapFile, ReadsBigEndianNanosecondFiles) {
    const Bytes data{
        0xa1, 0xb2, 0x3c, 0x4d, 0x00, 0x02, 0x00, 0x04, 0, 0, 0, 0, 0, 0, 0, 0,
        0x00, 0x00, 0xff, 0xff, 0x00, 0x00, 0x00, 0x01,  // snap 65535, Ethernet
        0x00, 0x00, 0x00, 0x05,                          // 5 s
        0x3b, 0x9a, 0xc9, 0xff,                          // 999999999 ns
        0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x02,  // 2 bytes
        0xab, 0xcd,
    };
    auto reader = open_bytes(data);
    ASSERT_TRUE(reader);
    EXPECT_TRUE(reader->nanosecond_precision());
    const auto record = reader->next();
    ASSERT_TRUE(record && record->has_value());
    EXPECT_EQ((*record)->timestamp.seconds, 5);
    EXPECT_EQ((*record)->timestamp.nanoseconds, 999999999u);
    EXPECT_EQ((*record)->data, (Bytes{0xab, 0xcd}));
}

TEST(PcapFile, EmptyCaptureEndsCleanly) {
    auto reader = open_bytes(file_header());
    ASSERT_TRUE(reader);
    const auto record = reader->next();
    ASSERT_TRUE(record);
    EXPECT_FALSE(record->has_value());
}

TEST(PcapFile, RejectsBadMagic) {
    Bytes data = file_header();
    data[0] = 'G';
    const auto reader = open_bytes(data);
    ASSERT_FALSE(reader);
    EXPECT_EQ(reader.error(), PcapError::BadMagic);
}

TEST(PcapFile, RejectsPcapng) {
    Bytes data = file_header();
    data[0] = 0x0a;
    data[1] = 0x0d;
    data[2] = 0x0d;
    data[3] = 0x0a;
    const auto reader = open_bytes(data);
    ASSERT_FALSE(reader);
    EXPECT_EQ(reader.error(), PcapError::BadMagic);
}

TEST(PcapFile, RejectsTruncatedFileHeader) {
    const Bytes full = file_header();
    for (std::size_t size = 0; size < full.size(); ++size) {
        const auto reader = open_bytes(Bytes(full.begin(), full.begin() + static_cast<std::ptrdiff_t>(size)));
        ASSERT_FALSE(reader) << "size " << size;
        EXPECT_EQ(reader.error(), PcapError::TruncatedHeader) << "size " << size;
    }
}

TEST(PcapFile, RejectsUnsupportedVersion) {
    Bytes data = file_header();
    data[4] = 0x01;
    const auto reader = open_bytes(data);
    ASSERT_FALSE(reader);
    EXPECT_EQ(reader.error(), PcapError::UnsupportedVersion);
}

TEST(PcapFile, RejectsNonEthernetLinkType) {
    const auto reader = open_bytes(file_header(101));  // raw IP
    ASSERT_FALSE(reader);
    EXPECT_EQ(reader.error(), PcapError::UnsupportedLinkType);
}

TEST(PcapFile, TruncatedRecordHeader) {
    const Bytes record = record_header(1, 0, 4, 4);
    for (std::size_t size = 1; size < record.size(); ++size) {
        Bytes data = file_header();
        data.insert(data.end(), record.begin(), record.begin() + static_cast<std::ptrdiff_t>(size));
        auto reader = open_bytes(data);
        ASSERT_TRUE(reader);
        const auto next = reader->next();
        ASSERT_FALSE(next) << "size " << size;
        EXPECT_EQ(next.error(), PcapError::TruncatedRecord);
    }
}

TEST(PcapFile, TruncatedRecordData) {
    auto reader = open_bytes(concat(concat(file_header(), record_header(1, 0, 10, 10)), {1, 2, 3}));
    ASSERT_TRUE(reader);
    const auto next = reader->next();
    ASSERT_FALSE(next);
    EXPECT_EQ(next.error(), PcapError::TruncatedRecord);
}

TEST(PcapFile, RejectsHugeRecordWithoutAllocating) {
    auto reader = open_bytes(concat(file_header(), record_header(1, 0, 0xFFFFFFFF, 0xFFFFFFFF)));
    ASSERT_TRUE(reader);
    const auto next = reader->next();
    ASSERT_FALSE(next);
    EXPECT_EQ(next.error(), PcapError::RecordTooLarge);
}

TEST(PcapFile, ClampsInvalidFractionAndOriginalLength) {
    // 2,000,000 us is out of range; original length 1 is below captured length 2.
    auto reader = open_bytes(concat(concat(file_header(), record_header(1, 2000000, 2, 1)), {9, 9}));
    ASSERT_TRUE(reader);
    const auto record = reader->next();
    ASSERT_TRUE(record && record->has_value());
    EXPECT_EQ((*record)->timestamp.nanoseconds, 999999999u);
    EXPECT_EQ((*record)->original_length, 2u);
}

TEST(PcapFile, MissingFileCannotBeOpened) {
    const auto reader = PcapReader::open_file("this-file-does-not-exist.pcap");
    ASSERT_FALSE(reader);
    EXPECT_EQ(reader.error(), PcapError::CannotOpen);
}

TEST(PcapFile, EveryPrefixOfAValidFileIsHandled) {
    const Bytes frame = tcp_frame();
    const auto frame_size = static_cast<std::uint32_t>(frame.size());
    const Bytes file = concat(concat(file_header(), record_header(1, 0, frame_size, frame_size)), frame);
    for (std::size_t size = 0; size <= file.size(); ++size) {
        auto reader = open_bytes(Bytes(file.begin(), file.begin() + static_cast<std::ptrdiff_t>(size)));
        if (!reader) {
            continue;
        }
        // Reads until end or error; must never crash or loop forever.
        for (int i = 0; i < 3; ++i) {
            const auto next = reader->next();
            if (!next || !next->has_value()) {
                break;
            }
        }
    }
}
