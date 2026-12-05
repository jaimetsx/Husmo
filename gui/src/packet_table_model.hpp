#pragma once

#include "husmo/decoder.hpp"
#include "husmo/format.hpp"
#include "husmo/i18n.hpp"
#include "husmo/packet.hpp"

#include "protocol_style.hpp"

#include <QAbstractTableModel>
#include <QString>
#include <QStringList>

#include <array>
#include <chrono>
#include <vector>

namespace husmo::gui {

// Packets shown in the main table, one row per packet. Packets are decoded
// once on arrival; their display text is cached and rebuilt when the
// language changes. Rows are tinted by protocol.
class PacketTableModel : public QAbstractTableModel {
    Q_OBJECT

public:
    enum Column {
        Number,
        Time,
        Interface,
        Protocol,
        Source,
        Destination,
        Length,
        Info,
        ColumnCount
    };

    explicit PacketTableModel(QObject* parent = nullptr);

    [[nodiscard]] int rowCount(const QModelIndex& parent = {}) const override;
    [[nodiscard]] int columnCount(const QModelIndex& parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex& index, int role) const override;
    [[nodiscard]] QVariant headerData(int section, Qt::Orientation orientation,
                                      int role) const override;

    void append(std::vector<PacketRecord> records);
    void clear();

    // Rebuilds every row's text and the column headers in `language`.
    void setLanguage(Language language);
    // nullptr shows times in UTC. The default is the local time zone.
    void setTimeZone(const std::chrono::time_zone* zone);
    // Names for the Interface column, indexed by PacketRecord::interface_id.
    void setInterfaceNames(QStringList names);
    // Picks the row tints that suit a light or a dark palette.
    void setColorScheme(ColorScheme scheme);

    [[nodiscard]] qsizetype malformedCount() const noexcept { return malformed_; }
    // The packet shown in `row`, or nullptr if there is no such row.
    [[nodiscard]] const PacketRecord* record(int row) const noexcept;

private:
    struct Row {
        PacketRecord record;  // kept for the per-layer and hex views
        DecodedPacket decoded;
        // Number and Interface are computed, not cached
        std::array<QString, ColumnCount> text;
        ProtocolKind kind = ProtocolKind::Other;
        bool malformed = false;
    };

    void fillText(Row& row) const;
    void refreshAllRows();

    std::vector<Row> rows_;
    FormatOptions options_;
    QStringList interfaceNames_;
    ColorScheme scheme_ = ColorScheme::Light;
    qsizetype malformed_ = 0;
};

}  // namespace husmo::gui
