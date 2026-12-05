#pragma once

#include <QStyledItemDelegate>

namespace husmo::gui {

// Draws the packet detail tree with each layer (a top-level row) in bold and
// with a layer icon, so the layers stand out from their fields.
class DetailDelegate : public QStyledItemDelegate {
    Q_OBJECT

public:
    using QStyledItemDelegate::QStyledItemDelegate;

protected:
    void initStyleOption(QStyleOptionViewItem* option, const QModelIndex& index) const override;
};

}  // namespace husmo::gui
