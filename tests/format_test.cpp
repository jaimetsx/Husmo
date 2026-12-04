#include "husmo/format.hpp"

#include "support/packet_builder.hpp"

#include <gtest/gtest.h>

#include <string>

using namespace husmo;
using namespace husmo::test;

namespace {

// 2024-01-02 03:04:05.678901234 UTC
constexpr Timestamp sample_time{.seconds = 1704164645, .nanoseconds = 678901234};

std::string summarize(const Bytes& frame, Language language = Language::English) {
    const PacketRecord record = make_record(frame, sample_time);
    return format_summary(record, decode_ethernet(record.data), {.language = language});
}

}  // namespace

TEST(Format, TimeOfDayInUtcWithMicroseconds) {
    EXPECT_EQ(format_time_of_day(sample_time, nullptr), "03:04:05.678901");
}

TEST(Format, TimeOfDayInAnotherZone) {
    const auto* madrid = std::chrono::locate_zone("Europe/Madrid");
    EXPECT_EQ(format_time_of_day(sample_time, madrid), "04:04:05.678901");
}

TEST(Format, AbsurdTimestampsDoNotOverflow) {
    EXPECT_NO_THROW((void)format_time_of_day({.seconds = INT64_MAX}, nullptr));
    EXPECT_NO_THROW((void)format_time_of_day({.seconds = INT64_MIN}, nullptr));
}

TEST(Format, TcpLine) {
    const std::string line = summarize(tcp_frame({}, {.flags = tcp_flag::syn | tcp_flag::ack}));
    // Columns: time, protocol (6), endpoints (46), size (6), unit, details.
    EXPECT_EQ(line,
              "03:04:05.678901  TCP    192.168.1.10:51234 -> 93.184.216.34:443        "
              "    54 bytes [SYN, ACK]");
}

TEST(Format, UdpLine) {
    const std::string line = summarize(udp_frame({}, 5353, 53));
    EXPECT_NE(line.find("UDP    192.168.1.10:5353 -> 93.184.216.34:53"), std::string::npos);
    EXPECT_NE(line.find(" 42 bytes"), std::string::npos);
}

TEST(Format, IcmpLineInBothLanguages) {
    const auto frame = icmp_frame({}, icmp_type::echo_request, 1, 2);
    const std::string english = summarize(frame, Language::English);
    const std::string spanish = summarize(frame, Language::Spanish);
    EXPECT_NE(english.find("ICMP   192.168.1.10 -> 93.184.216.34"), std::string::npos);
    EXPECT_NE(english.find("[echo request id=1 seq=2]"), std::string::npos);
    EXPECT_NE(spanish.find("[solicitud de eco id=1 seq=2]"), std::string::npos);
}

TEST(Format, NonIpFrameShowsMacAddresses) {
    const std::string line = summarize(ethernet(ether_type::arp, Bytes(28, 0)));
    EXPECT_NE(line.find("ARP    02:00:00:00:00:01 -> 02:00:00:00:00:02"), std::string::npos);
    EXPECT_NE(line.find("[not decoded]"), std::string::npos);
}

TEST(Format, UnknownEtherTypeShownInHex) {
    const std::string line = summarize(ethernet(0x88cc, Bytes(10, 0)));
    EXPECT_NE(line.find("0x88cc"), std::string::npos);
}

TEST(Format, MalformedPacketInBothLanguages) {
    auto frame = tcp_frame();
    frame.resize(frame.size() - 5);  // cut the TCP header
    frame[16] = 0x00;                 // make IPv4 total length match what is left
    frame[17] = static_cast<std::uint8_t>(frame.size() - ethernet_header_size);
    EXPECT_NE(summarize(frame, Language::English).find("TCP    192.168.1.10 -> 93.184.216.34"),
              std::string::npos);
    EXPECT_NE(summarize(frame, Language::English).find("[malformed TCP: truncated]"),
              std::string::npos);
    EXPECT_NE(summarize(frame, Language::Spanish).find("[TCP mal formado: truncado]"),
              std::string::npos);
}

TEST(Format, TruncatedPacketIsMarked) {
    PacketRecord record = make_record(udp_frame({}, 1, 2, Bytes(100, 0)), sample_time);
    record.data.resize(60);  // snapshot length cut, original length stays
    const std::string line =
        format_summary(record, decode_ethernet(record.data), {.language = Language::Spanish});
    EXPECT_NE(line.find("142 bytes"), std::string::npos);
    EXPECT_NE(line.find("[truncado]"), std::string::npos);
}

TEST(Format, SummarizeSplitsFields) {
    const PacketRecord record =
        make_record(tcp_frame({}, {.flags = tcp_flag::syn | tcp_flag::ack}), sample_time);
    const SummaryFields fields = summarize(record, decode_ethernet(record.data), {});
    EXPECT_EQ(fields.time, "03:04:05.678901");
    EXPECT_EQ(fields.protocol, "TCP");
    EXPECT_EQ(fields.source, "192.168.1.10:51234");
    EXPECT_EQ(fields.destination, "93.184.216.34:443");
    EXPECT_EQ(fields.length, 54u);
    EXPECT_EQ(fields.details, std::vector<std::string>{"SYN, ACK"});
    EXPECT_FALSE(fields.malformed);
}

TEST(Format, SummarizeMarksMalformedAndTranslatesDetails) {
    const Bytes frame(10, 0xff);  // not even a full Ethernet header
    const PacketRecord record = make_record(frame, sample_time);
    const SummaryFields fields =
        summarize(record, decode_ethernet(record.data), {.language = Language::Spanish});
    EXPECT_TRUE(fields.malformed);
    EXPECT_EQ(fields.protocol, "ETH");
    EXPECT_TRUE(fields.source.empty());
    EXPECT_EQ(fields.details, std::vector<std::string>{"Ethernet mal formado: truncado"});
}

TEST(Format, FragmentAndUnknownProtocol) {
    const std::string fragment = summarize(
        ethernet(ether_type::ipv4, ipv4({.fragment_offset = 185}, ip_protocol::udp, Bytes(8, 0))));
    EXPECT_NE(fragment.find("IPv4"), std::string::npos);
    EXPECT_NE(fragment.find("[fragment, offset 1480]"), std::string::npos);

    const std::string gre = summarize(ethernet(ether_type::ipv4, ipv4({}, 47, Bytes(4, 0))));
    EXPECT_NE(gre.find("[IP protocol 47]"), std::string::npos);
}
