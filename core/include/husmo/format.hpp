#pragma once

#include "husmo/decoder.hpp"
#include "husmo/i18n.hpp"
#include "husmo/packet.hpp"

#include <chrono>
#include <string>

namespace husmo {

struct FormatOptions {
    Language language = Language::English;
    // Zone used to display timestamps; nullptr means UTC.
    const std::chrono::time_zone* time_zone = nullptr;
};

// "HH:MM:SS.ffffff" in the given zone (nullptr means UTC).
[[nodiscard]] std::string format_time_of_day(const Timestamp& timestamp,
                                             const std::chrono::time_zone* zone);

// Short name of the highest decoded protocol: "TCP", "UDP", "ICMP", "IPv4",
// "ARP", "IPv6", or the EtherType in hex for anything else.
[[nodiscard]] std::string protocol_name(const DecodedPacket& packet);

// One line per packet: time, protocol, addresses and ports, size, details.
[[nodiscard]] std::string format_summary(const PacketRecord& record, const DecodedPacket& packet,
                                         const FormatOptions& options);

}  // namespace husmo
