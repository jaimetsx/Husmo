#pragma once

#include "husmo/packet.hpp"
#include "husmo/result.hpp"

#include <cstdint>
#include <filesystem>
#include <iosfwd>
#include <memory>
#include <optional>

namespace husmo {

// Classic libpcap capture files (not pcapng).
// Format: https://www.ietf.org/archive/id/draft-ietf-opsawg-pcap-04.html

enum class PcapError {
    CannotOpen,
    ReadFailed,
    WriteFailed,
    BadMagic,             // not a pcap file
    TruncatedHeader,      // file ends inside the 24-byte file header
    UnsupportedVersion,
    UnsupportedLinkType,  // only Ethernet is supported
    TruncatedRecord,      // file ends inside a packet
    RecordTooLarge,       // a packet claims more than pcap_max_record_length
};

namespace link_type {
inline constexpr std::uint32_t ethernet = 1;
}  // namespace link_type

// Upper bound for a single packet, so a corrupt length cannot make us
// allocate gigabytes. Matches libpcap's maximum snapshot length.
inline constexpr std::uint32_t pcap_max_record_length = 262'144;

class PcapReader {
public:
    [[nodiscard]] static Result<PcapReader, PcapError> open(std::unique_ptr<std::istream> stream);
    [[nodiscard]] static Result<PcapReader, PcapError> open_file(const std::filesystem::path& path);

    [[nodiscard]] std::uint32_t snap_length() const noexcept { return snap_length_; }
    [[nodiscard]] bool nanosecond_precision() const noexcept { return nanosecond_; }

    // The next packet, std::nullopt at a clean end of file, or an error.
    [[nodiscard]] Result<std::optional<PacketRecord>, PcapError> next();

private:
    PcapReader(std::unique_ptr<std::istream> stream, bool big_endian, bool nanosecond,
               std::uint32_t snap_length) noexcept;

    std::unique_ptr<std::istream> stream_;
    bool big_endian_ = false;
    bool nanosecond_ = false;
    std::uint32_t snap_length_ = 0;
};

// Writes little-endian, microsecond-precision Ethernet capture files.
class PcapWriter {
public:
    [[nodiscard]] static Result<PcapWriter, PcapError> create(std::unique_ptr<std::ostream> stream);
    [[nodiscard]] static Result<PcapWriter, PcapError> create_file(
        const std::filesystem::path& path);

    // Returns false if the record is too large or the stream failed.
    [[nodiscard]] bool write(const PacketRecord& record);

private:
    explicit PcapWriter(std::unique_ptr<std::ostream> stream) noexcept;

    std::unique_ptr<std::ostream> stream_;
};

}  // namespace husmo
