#include "packet_detail_model.hpp"

#include "support/packet_builder.hpp"

#include <gtest/gtest.h>

#include <QAbstractItemModelTester>
#include <QCoreApplication>

using namespace husmo;
using namespace husmo::test;
using husmo::gui::PacketDetailModel;

namespace {

class PacketDetailModelTest : public ::testing::Test {
protected:
    // Qt expects a valid argv with the program name.
    char program_name_[6] = "tests";
    char* argv_[2] = {program_name_, nullptr};
    int argc_ = 1;
    QCoreApplication app_{argc_, argv_};
    PacketDetailModel model_;
    // Checks every Qt model invariant after each change; aborts on violation.
    QAbstractItemModelTester tester_{&model_,
                                     QAbstractItemModelTester::FailureReportingMode::Fatal};

    [[nodiscard]] QString text(const QModelIndex& index) const {
        return model_.data(index, Qt::DisplayRole).toString();
    }
    [[nodiscard]] std::pair<qulonglong, qulonglong> range(const QModelIndex& index) const {
        return {model_.data(index, PacketDetailModel::ByteOffsetRole).toULongLong(),
                model_.data(index, PacketDetailModel::ByteLengthRole).toULongLong()};
    }
};

}  // namespace

TEST_F(PacketDetailModelTest, StartsEmpty) {
    EXPECT_EQ(model_.rowCount(), 0);
    EXPECT_TRUE(model_.frame().empty());
}

TEST_F(PacketDetailModelTest, ShowsLayersAndFieldsWithTheirBytes) {
    model_.setPacket(tcp_frame(), Language::English);
    ASSERT_EQ(model_.rowCount(), 3);
    const QModelIndex ethernet = model_.index(0, 0);
    EXPECT_TRUE(text(ethernet).startsWith(QStringLiteral("Ethernet II")));
    EXPECT_EQ(range(ethernet), std::make_pair(0ull, 14ull));

    ASSERT_EQ(model_.rowCount(ethernet), 3);
    const QModelIndex type = model_.index(2, 0, ethernet);
    EXPECT_EQ(text(type), QStringLiteral("Type: IPv4 (0x0800)"));
    EXPECT_EQ(range(type), std::make_pair(12ull, 2ull));

    const QModelIndex tcp = model_.index(2, 0);
    EXPECT_EQ(range(tcp), std::make_pair(34ull, 20ull));
    EXPECT_EQ(model_.frame(), tcp_frame());
}

TEST_F(PacketDetailModelTest, ItemsAreReadOnly) {
    model_.setPacket(tcp_frame(), Language::English);
    EXPECT_FALSE(model_.flags(model_.index(0, 0)).testFlag(Qt::ItemIsEditable));
}

TEST_F(PacketDetailModelTest, LanguageChangeRebuildsTheTree) {
    model_.setPacket(tcp_frame(), Language::English);
    model_.setLanguage(Language::Spanish);
    ASSERT_EQ(model_.rowCount(), 3);
    EXPECT_TRUE(text(model_.index(0, 0)).startsWith(QStringLiteral("Ethernet II, origen")));
    EXPECT_EQ(text(model_.index(0, 0, model_.index(0, 0))),
              QStringLiteral("Destino: 02:00:00:00:00:02"));
}

TEST_F(PacketDetailModelTest, ClearPacketEmptiesTheTree) {
    model_.setPacket(tcp_frame(), Language::English);
    model_.clearPacket();
    EXPECT_EQ(model_.rowCount(), 0);
    EXPECT_TRUE(model_.frame().empty());
    model_.setLanguage(Language::Spanish);  // nothing to rebuild
    EXPECT_EQ(model_.rowCount(), 0);
}

TEST_F(PacketDetailModelTest, MalformedPacketStillShowsANode) {
    model_.setPacket(Bytes(10, 0xff), Language::English);
    ASSERT_EQ(model_.rowCount(), 1);
    EXPECT_EQ(text(model_.index(0, 0)), QStringLiteral("malformed Ethernet: truncated"));
}
