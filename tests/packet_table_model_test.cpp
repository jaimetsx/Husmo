#include "packet_table_model.hpp"

#include "support/packet_builder.hpp"

#include <gtest/gtest.h>

#include <QAbstractItemModelTester>
#include <QColor>
#include <QCoreApplication>
#include <QSignalSpy>

using namespace husmo;
using namespace husmo::test;
using husmo::gui::PacketTableModel;

namespace {

constexpr Timestamp sample_time{.seconds = 1704164645, .nanoseconds = 678901234};

std::vector<PacketRecord> sample_records() {
    std::vector<PacketRecord> records;
    records.push_back(make_record(tcp_frame({}, {.flags = tcp_flag::syn}), sample_time));
    records.push_back(make_record(icmp_frame({}, icmp_type::echo_request, 1, 2), sample_time));
    records.push_back(make_record(Bytes(10, 0xff), sample_time));  // malformed
    return records;
}

QString text(const PacketTableModel& model, int row, int column) {
    return model.data(model.index(row, column), Qt::DisplayRole).toString();
}

class PacketTableModelTest : public ::testing::Test {
protected:
    // Qt expects a valid argv with the program name.
    char program_name_[6] = "tests";
    char* argv_[2] = {program_name_, nullptr};
    int argc_ = 1;
    QCoreApplication app_{argc_, argv_};
    PacketTableModel model_;
    // Checks every Qt model invariant after each change; aborts on violation.
    QAbstractItemModelTester tester_{&model_,
                                     QAbstractItemModelTester::FailureReportingMode::Fatal};

    void SetUp() override { model_.setTimeZone(nullptr); }
};

}  // namespace

TEST_F(PacketTableModelTest, StartsEmptyWithEveryColumn) {
    EXPECT_EQ(model_.rowCount(), 0);
    EXPECT_EQ(model_.columnCount(), PacketTableModel::ColumnCount);
    EXPECT_EQ(model_.headerData(PacketTableModel::Protocol, Qt::Horizontal, Qt::DisplayRole),
              QStringLiteral("Protocol"));
}

TEST_F(PacketTableModelTest, AppendFillsEveryColumn) {
    model_.append(sample_records());
    ASSERT_EQ(model_.rowCount(), 3);
    EXPECT_EQ(model_.data(model_.index(0, PacketTableModel::Number), Qt::DisplayRole).toInt(), 1);
    EXPECT_EQ(text(model_, 0, PacketTableModel::Time), QStringLiteral("03:04:05.678901"));
    EXPECT_EQ(text(model_, 0, PacketTableModel::Protocol), QStringLiteral("TCP"));
    EXPECT_EQ(text(model_, 0, PacketTableModel::Source), QStringLiteral("192.168.1.10:51234"));
    EXPECT_EQ(text(model_, 0, PacketTableModel::Destination), QStringLiteral("93.184.216.34:443"));
    EXPECT_EQ(text(model_, 0, PacketTableModel::Length), QStringLiteral("54"));
    EXPECT_EQ(text(model_, 0, PacketTableModel::Info), QStringLiteral("SYN"));
    EXPECT_EQ(text(model_, 1, PacketTableModel::Info), QStringLiteral("echo request id=1 seq=2"));
}

TEST_F(PacketTableModelTest, MalformedRowsAreCountedAndHighlighted) {
    model_.append(sample_records());
    EXPECT_EQ(model_.malformedCount(), 1);
    const auto background = [&](int row) {
        return model_.data(model_.index(row, PacketTableModel::Info), Qt::BackgroundRole)
            .value<QColor>();
    };
    EXPECT_EQ(background(2), gui::rowBackground(gui::ProtocolKind::Malformed,
                                                gui::ColorScheme::Light));
    EXPECT_EQ(background(0), gui::rowBackground(gui::ProtocolKind::Tcp, gui::ColorScheme::Light));
    EXPECT_NE(background(0), background(2));
}

TEST_F(PacketTableModelTest, RowsWithoutAKnownProtocolAreNotTinted) {
    // An IPv6 frame: husmo does not decode IPv6 yet.
    model_.append({make_record(ethernet(ether_type::ipv6, Bytes(40, 0)), sample_time)});
    EXPECT_FALSE(model_.data(model_.index(0, PacketTableModel::Info), Qt::BackgroundRole).isValid());
    EXPECT_FALSE(model_.data(model_.index(0, PacketTableModel::Info), Qt::ForegroundRole).isValid());
}

TEST_F(PacketTableModelTest, ColorSchemeChangesTheTints) {
    model_.append(sample_records());
    QSignalSpy data(&model_, &PacketTableModel::dataChanged);
    model_.setColorScheme(gui::ColorScheme::Dark);
    EXPECT_EQ(data.count(), 1);
    EXPECT_EQ(model_.data(model_.index(0, PacketTableModel::Time), Qt::BackgroundRole)
                  .value<QColor>(),
              gui::rowBackground(gui::ProtocolKind::Tcp, gui::ColorScheme::Dark));
    model_.setColorScheme(gui::ColorScheme::Dark);  // no change, no signal
    EXPECT_EQ(data.count(), 1);
}

TEST_F(PacketTableModelTest, ProtocolColumnShowsAColorSwatch) {
    model_.append(sample_records());
    EXPECT_EQ(model_.data(model_.index(1, PacketTableModel::Protocol), Qt::DecorationRole)
                  .value<QColor>(),
              gui::accentColor(gui::ProtocolKind::Icmp));
    EXPECT_FALSE(model_.data(model_.index(1, PacketTableModel::Info), Qt::DecorationRole).isValid());
}

TEST_F(PacketTableModelTest, InterfaceColumnNamesTheSource) {
    auto records = sample_records();
    records[1].interface_id = 1;
    records[2].interface_id = 7;  // no name for it
    model_.append(std::move(records));
    EXPECT_EQ(text(model_, 0, PacketTableModel::Interface), QString());

    QSignalSpy data(&model_, &PacketTableModel::dataChanged);
    model_.setInterfaceNames({QStringLiteral("Ethernet"), QStringLiteral("Wi-Fi")});
    EXPECT_EQ(data.count(), 1);
    EXPECT_EQ(text(model_, 0, PacketTableModel::Interface), QStringLiteral("Ethernet"));
    EXPECT_EQ(text(model_, 1, PacketTableModel::Interface), QStringLiteral("Wi-Fi"));
    EXPECT_EQ(text(model_, 2, PacketTableModel::Interface), QString());
    EXPECT_EQ(model_.headerData(PacketTableModel::Interface, Qt::Horizontal, Qt::DisplayRole),
              QStringLiteral("Interface"));
}

TEST_F(PacketTableModelTest, AppendingInBatchesKeepsNumbering) {
    model_.append(sample_records());
    model_.append(sample_records());
    ASSERT_EQ(model_.rowCount(), 6);
    EXPECT_EQ(model_.data(model_.index(5, PacketTableModel::Number), Qt::DisplayRole).toInt(), 6);
    EXPECT_EQ(model_.malformedCount(), 2);
    model_.append({});  // empty batches are ignored
    EXPECT_EQ(model_.rowCount(), 6);
}

TEST_F(PacketTableModelTest, ClearRemovesEverything) {
    model_.append(sample_records());
    model_.clear();
    EXPECT_EQ(model_.rowCount(), 0);
    EXPECT_EQ(model_.malformedCount(), 0);
}

TEST_F(PacketTableModelTest, LanguageChangeRebuildsTextAndHeaders) {
    model_.append(sample_records());
    QSignalSpy headers(&model_, &PacketTableModel::headerDataChanged);
    QSignalSpy data(&model_, &PacketTableModel::dataChanged);

    model_.setLanguage(Language::Spanish);

    EXPECT_EQ(headers.count(), 1);
    EXPECT_EQ(data.count(), 1);
    EXPECT_EQ(text(model_, 1, PacketTableModel::Info), QStringLiteral("solicitud de eco id=1 seq=2"));
    EXPECT_EQ(text(model_, 2, PacketTableModel::Info),
              QStringLiteral("Ethernet mal formado: truncado"));
}

TEST_F(PacketTableModelTest, InvalidIndexesReturnNothing) {
    model_.append(sample_records());
    EXPECT_FALSE(model_.data(model_.index(99, 0), Qt::DisplayRole).isValid());
    EXPECT_FALSE(model_.data(QModelIndex(), Qt::DisplayRole).isValid());
    EXPECT_FALSE(model_.headerData(0, Qt::Vertical, Qt::DisplayRole).isValid());
}

TEST_F(PacketTableModelTest, RecordGivesTheCapturedBytesOfARow) {
    const auto records = sample_records();
    model_.append(sample_records());
    ASSERT_NE(model_.record(1), nullptr);
    EXPECT_EQ(model_.record(1)->data, records[1].data);
    EXPECT_EQ(model_.record(-1), nullptr);
    EXPECT_EQ(model_.record(3), nullptr);
}
