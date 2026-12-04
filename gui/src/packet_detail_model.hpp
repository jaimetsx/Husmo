#pragma once

#include "husmo/i18n.hpp"

#include <QStandardItemModel>

#include <cstdint>
#include <vector>

namespace husmo::gui {

// The layers and fields of one packet as a tree, from husmo::dissect(). Each
// item carries the bytes it describes, for highlighting in the hex view.
class PacketDetailModel : public QStandardItemModel {
    Q_OBJECT

public:
    enum Role {
        ByteOffsetRole = Qt::UserRole + 1,  // qulonglong: first byte in the frame
        ByteLengthRole,                     // qulonglong: number of bytes
    };

    explicit PacketDetailModel(QObject* parent = nullptr);

    void setPacket(std::vector<std::uint8_t> frame, Language language);
    void clearPacket();
    // Rebuilds the tree of the current packet in `language`.
    void setLanguage(Language language);

    [[nodiscard]] const std::vector<std::uint8_t>& frame() const noexcept { return frame_; }

private:
    std::vector<std::uint8_t> frame_;
};

}  // namespace husmo::gui
