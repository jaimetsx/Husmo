#pragma once

#include "husmo/byte_reader.hpp"

#include <QPlainTextEdit>

#include <cstddef>

namespace husmo::gui {

// Read-only hex dump of one packet that can highlight a range of its bytes,
// both in the hex digits and in the text column.
class HexView : public QPlainTextEdit {
    Q_OBJECT

public:
    explicit HexView(QWidget* parent = nullptr);

    // Shows `bytes` with nothing highlighted.
    void setData(ByteSpan bytes);
    void clearData();
    // Highlights the bytes [offset, offset + length) and scrolls to them; a
    // length of 0 removes the highlight.
    void highlight(std::size_t offset, std::size_t length);

private:
    std::size_t size_ = 0;
};

}  // namespace husmo::gui
