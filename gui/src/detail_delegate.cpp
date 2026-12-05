#include "detail_delegate.hpp"

#include "icons.hpp"

namespace husmo::gui {

void DetailDelegate::initStyleOption(QStyleOptionViewItem* option,
                                     const QModelIndex& index) const {
    QStyledItemDelegate::initStyleOption(option, index);
    if (index.parent().isValid()) {
        return;  // a field
    }
    option->font.setBold(true);
    option->icon = icon(IconName::Layer);
    option->features |= QStyleOptionViewItem::HasDecoration;
    option->decorationSize = {16, 16};
}

}  // namespace husmo::gui
