#include "husmo/pcap_file.hpp"

#include "husmo/byte_reader.hpp"

#include <algorithm>
#include <array>
#include <fstream>
#include <istream>
#include <ostream>
#include <span>
#include <utility>

namespace husmo {

namespace {

constexpr std::uint32_t magic_microseconds = 0xA1B2C3D4;
constexpr std::uint32_t magic_nanoseconds = 0xA1B23C4D;
constexpr std::uint32_t magic_microseconds_swapped = 0xD4C3B2A1;
constexpr std::uint32_t magic_nanoseconds_swapped = 0x4D3CB2A1;
constexpr std::uint16_t supported_major_version = 2;
constexpr std::size_t file_header_size = 24;
constexpr std::size_t record_header_size = 16;
constexpr std::uint32_t max_nanoseconds = 999'999'999;

// Reads up to buffer.size() bytes; returns how many were read.
[[nodiscard]] std::size_t read_some(std::istream& stream, std::span<std::uint8_t> buffer) {
    stream.read(reinterpret_cast<char*>(buffer.data()),
                static_cast<std::streamsize>(buffer.size()));
    return static_cast<std::size_t>(stream.gcount());
}

// Field readers for a buffer whose size has already been checked.
[[nodiscard]] std::uint16_t read_u16(ByteReader& reader, bool big_endian) {
    return big_endian ? *reader.read_u16_be() : *reader.read_u16_le();
}
[[nodiscard]] std::uint32_t read_u32(ByteReader& reader, bool big_endian) {
    return big_endian ? *reader.read_u32_be() : *reader.read_u32_le();
}

void write_u16_le(std::ostream& stream, std::uint16_t value) {
    const std::array<char, 2> bytes{static_cast<char>(value & 0xFF),
                                    static_cast<char>(value >> 8)};
    stream.write(bytes.data(), bytes.size());
}
void write_u32_le(std::ostream& stream, std::uint32_t value) {
    write_u16_le(stream, static_cast<std::uint16_t>(value & 0xFFFF));
    write_u16_le(stream, static_cast<std::uint16_t>(value >> 16));
}

}  // namespace

PcapReader::PcapReader(std::unique_ptr<std::istream> stream, bool big_endian, bool nanosecond,
                       std::uint32_t snap_length) noexcept
    : stream_(std::move(stream)),
      big_endian_(big_endian),
      nanosecond_(nanosecond),
      snap_length_(snap_length) {}

Result<PcapReader, PcapError> PcapReader::open(std::unique_ptr<std::istream> stream) {
    if (!stream || !*stream) {
        return PcapError::CannotOpen;
    }

    std::array<std::uint8_t, file_header_size> header{};
    const std::size_t read = read_some(*stream, header);
    if (stream->bad()) {
        return PcapError::ReadFailed;
    }
    if (read < sizeof(std::uint32_t)) {
        return PcapError::TruncatedHeader;
    }

    ByteReader reader(header);
    bool big_endian = false;
    bool nanosecond = false;
    switch (*reader.read_u32_le()) {
    case magic_microseconds: break;
    case magic_nanoseconds: nanosecond = true; break;
    case magic_microseconds_swapped: big_endian = true; break;
    case magic_nanoseconds_swapped: big_endian = nanosecond = true; break;
    default: return PcapError::BadMagic;
    }
    if (read < file_header_size) {
        return PcapError::TruncatedHeader;
    }

    const std::uint16_t major_version = read_u16(reader, big_endian);
    (void)read_u16(reader, big_endian);  // minor version
    (void)reader.skip(8);                // reserved (formerly thiszone and sigfigs)
    const std::uint32_t snap_length = read_u32(reader, big_endian);
    // The upper bits may carry FCS information; the link type is the low 16.
    const std::uint32_t link = read_u32(reader, big_endian) & 0xFFFF;

    if (major_version != supported_major_version) {
        return PcapError::UnsupportedVersion;
    }
    if (link != link_type::ethernet) {
        return PcapError::UnsupportedLinkType;
    }
    return PcapReader(std::move(stream), big_endian, nanosecond, snap_length);
}

Result<PcapReader, PcapError> PcapReader::open_file(const std::filesystem::path& path) {
    auto stream = std::make_unique<std::ifstream>(path, std::ios::binary);
    if (!stream->is_open()) {
        return PcapError::CannotOpen;
    }
    return open(std::move(stream));
}

Result<std::optional<PacketRecord>, PcapError> PcapReader::next() {
    std::array<std::uint8_t, record_header_size> header{};
    const std::size_t read = read_some(*stream_, header);
    if (stream_->bad()) {
        return PcapError::ReadFailed;
    }
    if (read == 0) {
        return std::optional<PacketRecord>{};
    }
    if (read < record_header_size) {
        return PcapError::TruncatedRecord;
    }

    ByteReader reader(header);
    const std::uint32_t seconds = read_u32(reader, big_endian_);
    const std::uint32_t fraction = read_u32(reader, big_endian_);
    const std::uint32_t captured_length = read_u32(reader, big_endian_);
    const std::uint32_t original_length = read_u32(reader, big_endian_);

    if (captured_length > pcap_max_record_length) {
        return PcapError::RecordTooLarge;
    }

    PacketRecord record;
    record.timestamp.seconds = seconds;
    // Clamp out-of-range fractions instead of rejecting the whole file.
    const std::uint64_t nanoseconds =
        nanosecond_ ? fraction : static_cast<std::uint64_t>(fraction) * 1000;
    record.timestamp.nanoseconds =
        static_cast<std::uint32_t>(std::min<std::uint64_t>(nanoseconds, max_nanoseconds));
    record.original_length = std::max(original_length, captured_length);
    record.data.resize(captured_length);

    if (read_some(*stream_, record.data) != captured_length) {
        return stream_->bad() ? PcapError::ReadFailed : PcapError::TruncatedRecord;
    }
    return std::optional<PacketRecord>{std::move(record)};
}

PcapWriter::PcapWriter(std::unique_ptr<std::ostream> stream) noexcept
    : stream_(std::move(stream)) {}

Result<PcapWriter, PcapError> PcapWriter::create(std::unique_ptr<std::ostream> stream) {
    if (!stream || !*stream) {
        return PcapError::CannotOpen;
    }
    write_u32_le(*stream, magic_microseconds);
    write_u16_le(*stream, supported_major_version);
    write_u16_le(*stream, 4);  // minor version
    write_u32_le(*stream, 0);  // reserved
    write_u32_le(*stream, 0);  // reserved
    write_u32_le(*stream, pcap_max_record_length);
    write_u32_le(*stream, link_type::ethernet);
    if (!*stream) {
        return PcapError::WriteFailed;
    }
    return PcapWriter(std::move(stream));
}

Result<PcapWriter, PcapError> PcapWriter::create_file(const std::filesystem::path& path) {
    auto stream = std::make_unique<std::ofstream>(path, std::ios::binary | std::ios::trunc);
    if (!stream->is_open()) {
        return PcapError::CannotOpen;
    }
    return create(std::move(stream));
}

bool PcapWriter::write(const PacketRecord& record) {
    if (record.data.size() > pcap_max_record_length) {
        return false;
    }
    constexpr std::int64_t max_seconds = 0xFFFF'FFFF;
    const auto seconds =
        static_cast<std::uint32_t>(std::clamp<std::int64_t>(record.timestamp.seconds, 0, max_seconds));
    const auto captured_length = static_cast<std::uint32_t>(record.data.size());

    write_u32_le(*stream_, seconds);
    write_u32_le(*stream_, std::min(record.timestamp.nanoseconds, max_nanoseconds) / 1000);
    write_u32_le(*stream_, captured_length);
    write_u32_le(*stream_, std::max(record.original_length, captured_length));
    stream_->write(reinterpret_cast<const char*>(record.data.data()),
                   static_cast<std::streamsize>(record.data.size()));
    return static_cast<bool>(*stream_);
}

}  // namespace husmo
