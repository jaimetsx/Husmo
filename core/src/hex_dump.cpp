#include "husmo/hex_dump.hpp"

#include <algorithm>
#include <format>

namespace husmo {

HexDumpLayout hex_dump_layout(std::size_t data_size) noexcept {
    // The last line starts at the highest offset; 4 digits hold up to 0xffff.
    constexpr std::size_t max_short_offset = 0xFFFF;
    const std::size_t last_offset =
        data_size == 0 ? 0 : (data_size - 1) / hex_dump_bytes_per_line * hex_dump_bytes_per_line;
    return HexDumpLayout{.offset_width = last_offset > max_short_offset ? 8u : 4u};
}

std::vector<std::string> hex_dump(ByteSpan data) {
    const HexDumpLayout layout = hex_dump_layout(data.size());
    const std::size_t ascii_start = layout.ascii_column(0);

    std::vector<std::string> lines;
    lines.reserve((data.size() + hex_dump_bytes_per_line - 1) / hex_dump_bytes_per_line);
    for (std::size_t offset = 0; offset < data.size(); offset += hex_dump_bytes_per_line) {
        const ByteSpan row =
            data.subspan(offset, std::min(hex_dump_bytes_per_line, data.size() - offset));

        std::string line(ascii_start + row.size(), ' ');
        const std::string offset_text = std::format("{:0{}x}", offset, layout.offset_width);
        std::ranges::copy(offset_text, line.begin());
        for (std::size_t i = 0; i < row.size(); ++i) {
            const std::string hex = std::format("{:02x}", row[i]);
            std::ranges::copy(hex, line.begin() + static_cast<std::ptrdiff_t>(layout.hex_column(i)));
            const bool printable = row[i] >= 0x20 && row[i] < 0x7F;
            line[layout.ascii_column(i)] = printable ? static_cast<char>(row[i]) : '.';
        }
        lines.push_back(std::move(line));
    }
    return lines;
}

std::vector<HexDumpSpan> hex_dump_spans(std::size_t data_size, std::size_t offset,
                                        std::size_t length) {
    if (offset >= data_size) {
        return {};
    }
    // Written so that a huge length cannot overflow.
    const std::size_t end = offset + std::min(length, data_size - offset);
    const HexDumpLayout layout = hex_dump_layout(data_size);

    std::vector<HexDumpSpan> spans;
    for (std::size_t first = offset; first < end;) {
        const std::size_t line = first / hex_dump_bytes_per_line;
        const std::size_t line_end = std::min(end, (line + 1) * hex_dump_bytes_per_line);
        const std::size_t first_index = first % hex_dump_bytes_per_line;
        const std::size_t last_index = (line_end - 1) % hex_dump_bytes_per_line;
        spans.push_back({line, layout.hex_column(first_index), layout.hex_column(last_index) + 2});
        spans.push_back(
            {line, layout.ascii_column(first_index), layout.ascii_column(last_index) + 1});
        first = line_end;
    }
    return spans;
}

}  // namespace husmo
