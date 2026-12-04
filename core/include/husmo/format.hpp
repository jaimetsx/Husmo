#pragma once

#include "husmo/decoder.hpp"
#include "husmo/i18n.hpp"
#include "husmo/packet.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace husmo {

struct FormatOptions {
    Language language = Language::English;
    // Zone used to display timestamps; nullptr means UTC.
    const std::chrono::time_zone* time_zone = nullptr;
};

// The summary of one packet, field by field, ready to display.
struct SummaryFields {
    std::string time;         // "HH:MM:SS.ffffff"
    std::string protocol;     // see protocol_name()
    std::string source;       // address[:port], or MAC for non-IPv4 frames; may be empty
    std::string destination;
    std::size_t length = 0;   // bytes on the wire
    std::vector<std::string> details;  // TCP flags, ICMP type, problems found
    bool malformed = false;
};

[[nodiscard]] SummaryFields summarize(const PacketRecord& record, const DecodedPacket& packet,
                                      const FormatOptions& options);

// Reason a header could not be parsed, e.g. "invalid header length".
[[nodiscard]] std::string_view parse_error_text(ParseError error, Language language) noexcept;

// Name of an ICMP message type, e.g. "echo request"; unknown types show their
// type and code numbers.
[[nodiscard]] std::string icmp_type_description(std::uint8_t type, std::uint8_t code,
                                                 Language language);

// "HH:MM:SS.ffffff" in the given zone (nullptr means UTC).
[[nodiscard]] std::string format_time_of_day(const Timestamp& timestamp,
                                             const std::chrono::time_zone* zone);

// Short name of the highest decoded protocol: "TCP", "UDP", "ICMP", "IPv4",
// "ARP", "IPv6", or the EtherType in hex for anything else.
[[nodiscard]] std::string protocol_name(const DecodedPacket& packet);

// summarize() as a single line: time, protocol, addresses and ports, size,
// details.
[[nodiscard]] std::string format_summary(const PacketRecord& record, const DecodedPacket& packet,
                                         const FormatOptions& options);

}  // namespace husmo
