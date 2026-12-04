#include "packet_detail_model.hpp"

#include "husmo/detail.hpp"

#include <utility>

namespace husmo::gui {

namespace {

void appendNodes(QStandardItem* parent, const std::vector<DetailNode>& nodes) {
    for (const DetailNode& node : nodes) {
        auto* item = new QStandardItem(QString::fromStdString(node.text));
        item->setEditable(false);
        item->setData(static_cast<qulonglong>(node.offset), PacketDetailModel::ByteOffsetRole);
        item->setData(static_cast<qulonglong>(node.length), PacketDetailModel::ByteLengthRole);
        appendNodes(item, node.children);
        parent->appendRow(item);  // the parent takes ownership
    }
}

}  // namespace

PacketDetailModel::PacketDetailModel(QObject* parent) : QStandardItemModel(parent) {}

void PacketDetailModel::setPacket(std::vector<std::uint8_t> frame, Language language) {
    frame_ = std::move(frame);
    setLanguage(language);
}

void PacketDetailModel::clearPacket() {
    frame_.clear();
    clear();
}

void PacketDetailModel::setLanguage(Language language) {
    // Building the items outside the model and adding them in one go keeps
    // the views from updating once per field.
    clear();
    if (frame_.empty()) {
        return;
    }
    QStandardItem root;
    appendNodes(&root, dissect(frame_, language));
    QList<QStandardItem*> layers = root.takeColumn(0);
    for (QStandardItem* layer : layers) {
        appendRow(layer);
    }
}

}  // namespace husmo::gui
