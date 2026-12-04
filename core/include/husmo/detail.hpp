#pragma once

#include "husmo/byte_reader.hpp"
#include "husmo/i18n.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace husmo {

// One line of the per-layer detail view: a layer, a field of a layer, or a
// note about the packet. `offset` and `length` give the bytes of the frame it
// describes, so a viewer can highlight them; they always lie within the
// frame. Notes about the packet as a whole have length 0.
struct DetailNode {
    std::string text;
    std::size_t offset = 0;
    std::size_t length = 0;
    std::vector<DetailNode> children;
};

// Breaks an Ethernet frame into layers (top-level nodes) and their fields
// (children), translated to `language`. Decodes as deep as decode_ethernet()
// and never fails: a malformed header becomes a node covering the bytes that
// could not be decoded.
[[nodiscard]] std::vector<DetailNode> dissect(ByteSpan frame, Language language);

// The node texts as plain lines, each level indented four more spaces.
[[nodiscard]] std::vector<std::string> detail_lines(const std::vector<DetailNode>& nodes);

}  // namespace husmo
