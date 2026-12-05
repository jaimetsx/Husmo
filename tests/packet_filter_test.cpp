#include "husmo/capture.hpp"

#include "support/packet_builder.hpp"

#include <gtest/gtest.h>

using namespace husmo;
using namespace husmo::capture;
using namespace husmo::test;

namespace {

// BPF compilation lives in Npcap's wpcap.dll. CI runners have only the SDK,
// so these tests run on developer machines with Npcap installed.
class PacketFilterTest : public ::testing::Test {
protected:
    void SetUp() override {
        if (!npcap_available()) {
            GTEST_SKIP() << "Npcap is not installed";
        }
    }

    static PacketFilter compile(const std::string& expression) {
        auto filter = PacketFilter::compile(expression);
        EXPECT_TRUE(filter) << expression << ": " << (filter ? "" : filter.error().detail);
        return std::move(filter).value();
    }
};

}  // namespace

TEST_F(PacketFilterTest, AcceptsAndRejectsByProtocol) {
    const PacketRecord tcp = make_record(tcp_frame());
    const PacketRecord udp = make_record(udp_frame());
    const PacketRecord icmp = make_record(icmp_frame());

    const PacketFilter only_tcp = compile("tcp");
    EXPECT_TRUE(only_tcp.matches(tcp));
    EXPECT_FALSE(only_tcp.matches(udp));
    EXPECT_FALSE(only_tcp.matches(icmp));

    const PacketFilter not_tcp = compile("not tcp");
    EXPECT_FALSE(not_tcp.matches(tcp));
    EXPECT_TRUE(not_tcp.matches(udp));
    EXPECT_TRUE(not_tcp.matches(icmp));
}

TEST_F(PacketFilterTest, MatchesPortsAndHosts) {
    // packet_builder's TCP frame goes from 192.168.1.10:51234 to 93.184.216.34:443.
    const PacketRecord tcp = make_record(tcp_frame());
    EXPECT_TRUE(compile("tcp port 443").matches(tcp));
    EXPECT_TRUE(compile("tcp src port 51234").matches(tcp));
    EXPECT_FALSE(compile("tcp port 80").matches(tcp));
    EXPECT_TRUE(compile("host 93.184.216.34").matches(tcp));
    EXPECT_TRUE(compile("src net 192.168.1.0/24 and dst host 93.184.216.34").matches(tcp));
    EXPECT_FALSE(compile("dst net 10.0.0.0/8").matches(tcp));
}

TEST_F(PacketFilterTest, EmptyExpressionAcceptsEverything) {
    EXPECT_TRUE(compile("").matches(make_record(udp_frame())));
}

TEST_F(PacketFilterTest, ReportsSyntaxErrors) {
    for (const std::string bad : {"tcp prot 80", "port", "host 999.1.1.1", "(tcp"}) {
        const auto filter = PacketFilter::compile(bad);
        ASSERT_FALSE(filter) << bad;
        EXPECT_EQ(filter.error().kind, CaptureErrorKind::InvalidFilter) << bad;
        EXPECT_FALSE(filter.error().detail.empty()) << bad;
    }
}

TEST_F(PacketFilterTest, RejectsTruncatedAndEmptyFramesSafely) {
    EXPECT_FALSE(compile("tcp").matches(make_record({})));
    EXPECT_FALSE(compile("tcp port 443").matches(make_record(Bytes(20, 0x00))));
}

TEST_F(PacketFilterTest, SurvivesBeingMoved) {
    PacketFilter filter = compile("udp");
    PacketFilter moved = std::move(filter);
    EXPECT_TRUE(moved.matches(make_record(udp_frame())));
}
