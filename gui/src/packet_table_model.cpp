#include "packet_table_model.hpp"

#include <QColor>
#include <QStringList>

#include <utility>

namespace husmo::gui {

namespace {

[[nodiscard]] const std::chrono::time_zone* local_time_zone() noexcept {
    try {
        return std::chrono::current_zone();
    } catch (...) {
        return nullptr;  // no time zone database: show UTC
    }
}

}  // namespace

PacketTableModel::PacketTableModel(QObject* parent) : QAbstractTableModel(parent) {
    options_.time_zone = local_time_zone();
}

int PacketTableModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(rows_.size());
}

int PacketTableModel::columnCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : ColumnCount;
}

QVariant PacketTableModel::data(const QModelIndex& index, int role) const {
    if (!checkIndex(index, CheckIndexOption::IndexIsValid | CheckIndexOption::ParentIsInvalid)) {
        return {};
    }
    const Row& row = rows_[static_cast<std::size_t>(index.row())];
    const int column = index.column();

    switch (role) {
    case Qt::DisplayRole:
        if (column == Number) {
            return index.row() + 1;
        }
        if (column == Interface) {
            return interfaceNames_.value(static_cast<qsizetype>(row.record.interface_id));
        }
        return row.text[static_cast<std::size_t>(column)];
    case Qt::DecorationRole:
        // A small swatch of the protocol's color next to its name.
        if (column == Protocol) {
            return accentColor(row.kind);
        }
        return {};
    case Qt::ToolTipRole:
        if (column == Info) {
            return row.text[Info];
        }
        return {};
    case Qt::TextAlignmentRole:
        if (column == Number || column == Length) {
            return QVariant::fromValue(Qt::AlignRight | Qt::AlignVCenter);
        }
        return {};
    case Qt::BackgroundRole:
        if (const QColor color = rowBackground(row.kind, scheme_); color.isValid()) {
            return color;
        }
        return {};
    case Qt::ForegroundRole:
        if (const QColor color = rowForeground(row.kind, scheme_); color.isValid()) {
            return color;
        }
        return {};
    default:
        return {};
    }
}

QVariant PacketTableModel::headerData(int section, Qt::Orientation orientation, int role) const {
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole) {
        return {};
    }
    switch (section) {
    case Number: return tr("No.");
    case Time: return tr("Time");
    case Interface: return tr("Interface");
    case Protocol: return tr("Protocol");
    case Source: return tr("Source");
    case Destination: return tr("Destination");
    case Length: return tr("Length");
    case Info: return tr("Info");
    default: return {};
    }
}

void PacketTableModel::append(std::vector<PacketRecord> records) {
    if (records.empty()) {
        return;
    }
    const auto first = static_cast<int>(rows_.size());
    const auto last = first + static_cast<int>(records.size()) - 1;
    beginInsertRows({}, first, last);
    rows_.reserve(rows_.size() + records.size());
    for (PacketRecord& record : records) {
        Row row;
        row.record = std::move(record);
        row.decoded = decode_ethernet(row.record.data);
        fillText(row);
        if (row.malformed) {
            ++malformed_;
        }
        rows_.push_back(std::move(row));
    }
    endInsertRows();
}

void PacketTableModel::clear() {
    beginResetModel();
    rows_.clear();
    malformed_ = 0;
    endResetModel();
}

void PacketTableModel::setLanguage(Language language) {
    options_.language = language;
    refreshAllRows();
    emit headerDataChanged(Qt::Horizontal, 0, ColumnCount - 1);
}

void PacketTableModel::setTimeZone(const std::chrono::time_zone* zone) {
    options_.time_zone = zone;
    refreshAllRows();
}

void PacketTableModel::setInterfaceNames(QStringList names) {
    interfaceNames_ = std::move(names);
    if (!rows_.empty()) {
        emit dataChanged(index(0, Interface), index(rowCount() - 1, Interface), {Qt::DisplayRole});
    }
}

void PacketTableModel::setColorScheme(ColorScheme scheme) {
    if (scheme == scheme_) {
        return;
    }
    scheme_ = scheme;
    if (!rows_.empty()) {
        emit dataChanged(index(0, 0), index(rowCount() - 1, ColumnCount - 1),
                         {Qt::BackgroundRole, Qt::ForegroundRole});
    }
}

const PacketRecord* PacketTableModel::record(int row) const noexcept {
    if (row < 0 || static_cast<std::size_t>(row) >= rows_.size()) {
        return nullptr;
    }
    return &rows_[static_cast<std::size_t>(row)].record;
}

void PacketTableModel::fillText(Row& row) const {
    const SummaryFields fields = summarize(row.record, row.decoded, options_);
    QStringList details;
    for (const std::string& detail : fields.details) {
        details.append(QString::fromStdString(detail));
    }
    row.text[Time] = QString::fromStdString(fields.time);
    row.text[Protocol] = QString::fromStdString(fields.protocol);
    row.text[Source] = QString::fromStdString(fields.source);
    row.text[Destination] = QString::fromStdString(fields.destination);
    row.text[Length] = QString::number(fields.length);
    row.text[Info] = details.join(QStringLiteral(" · "));
    row.malformed = fields.malformed;
    row.kind = classify(row.decoded);
}

void PacketTableModel::refreshAllRows() {
    if (rows_.empty()) {
        return;
    }
    for (Row& row : rows_) {
        fillText(row);
    }
    emit dataChanged(index(0, 0), index(rowCount() - 1, ColumnCount - 1));
}

}  // namespace husmo::gui
