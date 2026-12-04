#pragma once

#include "husmo/byte_reader.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace husmo {

inline constexpr std::size_t hex_dump_bytes_per_line = 16;

// Where each part of a hex dump line sits, so a viewer can highlight the
// characters of a given byte. Columns count characters from the start of the
// line; `index_in_line` is the byte's position within its line (0-15).
struct HexDumpLayout {
    std::size_t offset_width = 4;  // hex digits of the offset column

    [[nodiscard]] constexpr std::size_t hex_column(std::size_t index_in_line) const noexcept {
        // Offset, two spaces, "xx " per byte and an extra space after the
        // eighth byte.
        return offset_width + 2 + index_in_line * 3 + (index_in_line >= 8 ? 1 : 0);
    }
    [[nodiscard]] constexpr std::size_t ascii_column(std::size_t index_in_line) const noexcept {
        return hex_column(hex_dump_bytes_per_line) + 1 + index_in_line;
    }
};

// Layout used by hex_dump() for data of the given size: the offset column
// grows from 4 to 8 digits when 4 cannot hold every offset.
[[nodiscard]] HexDumpLayout hex_dump_layout(std::size_t data_size) noexcept;

// Classic hex dump, one line per 16 bytes:
// "0000  45 00 00 3c 1c 46 40 00  40 06 b1 e6 c0 a8 01 0a  E..<.F@.@......."
// Bytes outside printable ASCII appear as '.' in the text column.
[[nodiscard]] std::vector<std::string> hex_dump(ByteSpan data);

// Characters [first_column, end_column) of one line of a hex dump.
struct HexDumpSpan {
    std::size_t line = 0;
    std::size_t first_column = 0;
    std::size_t end_column = 0;

    friend constexpr bool operator==(const HexDumpSpan&, const HexDumpSpan&) = default;
};

// What to highlight in hex_dump() of `data_size` bytes to mark the bytes
// [offset, offset + length): for each line they touch, a span over their hex
// digits and then one over their text characters. Bytes past the end of the
// data are ignored.
[[nodiscard]] std::vector<HexDumpSpan> hex_dump_spans(std::size_t data_size, std::size_t offset,
                                                      std::size_t length);

}  // namespace husmo
