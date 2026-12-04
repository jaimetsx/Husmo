#pragma once

#include <cstdint>
#include <vector>

namespace husmo {

// Seconds and nanoseconds since the Unix epoch (UTC).
struct Timestamp {
    std::int64_t seconds = 0;
    std::uint32_t nanoseconds = 0;  // always < 1'000'000'000
};

// One captured frame, from a live capture or a capture file.
struct PacketRecord {
    Timestamp timestamp;
    std::uint32_t original_length = 0;  // length on the wire
    std::vector<std::uint8_t> data;     // captured bytes, possibly fewer
};

}  // namespace husmo
