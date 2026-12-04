#include "hex_view.hpp"

#include "husmo/hex_dump.hpp"

#include <QFontDatabase>
#include <QList>
#include <QStringList>
#include <QTextBlock>

namespace husmo::gui {

HexView::HexView(QWidget* parent) : QPlainTextEdit(parent) {
    setReadOnly(true);
    setUndoRedoEnabled(false);
    setLineWrapMode(QPlainTextEdit::NoWrap);
    setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
}

void HexView::setData(ByteSpan bytes) {
    QStringList lines;
    for (const std::string& line : hex_dump(bytes)) {
        lines.append(QString::fromStdString(line));
    }
    size_ = bytes.size();
    setExtraSelections({});
    setPlainText(lines.join(QLatin1Char('\n')));
}

void HexView::clearData() {
    size_ = 0;
    setExtraSelections({});
    clear();
}

void HexView::highlight(std::size_t offset, std::size_t length) {
    // Extra selections color text without touching the user's own selection.
    QList<QTextEdit::ExtraSelection> selections;
    for (const HexDumpSpan& span : hex_dump_spans(size_, offset, length)) {
        const QTextBlock block = document()->findBlockByNumber(static_cast<int>(span.line));
        if (!block.isValid()) {
            continue;
        }
        QTextEdit::ExtraSelection selection;
        selection.cursor = QTextCursor(block);
        selection.cursor.setPosition(block.position() + static_cast<int>(span.first_column));
        selection.cursor.setPosition(block.position() + static_cast<int>(span.end_column),
                                     QTextCursor::KeepAnchor);
        selection.format.setBackground(palette().highlight());
        selection.format.setForeground(palette().highlightedText());
        selections.append(selection);
    }
    setExtraSelections(selections);

    if (!selections.isEmpty()) {
        QTextCursor start = selections.front().cursor;
        start.clearSelection();
        setTextCursor(start);
        ensureCursorVisible();
    }
}

}  // namespace husmo::gui
