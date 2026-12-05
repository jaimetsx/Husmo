#include "elapsed_time.hpp"
#include "protocol_style.hpp"

#include "support/packet_builder.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>

using namespace husmo;
using namespace husmo::gui;
using namespace husmo::test;
using namespace std::chrono_literals;

namespace {

ProtocolKind kind_of(const Bytes& frame) {
    return classify(decode_ethernet(frame));
}

constexpr std::array tinted_kinds{ProtocolKind::Tcp,  ProtocolKind::Udp, ProtocolKind::Icmp,
                                  ProtocolKind::Ipv4, ProtocolKind::Arp, ProtocolKind::Malformed};

// Relative luminance as in WCAG 2, from 0 (black) to 1 (white).
double luminance(const QColor& color) {
    const auto channel = [](double value) {
        return value <= 0.03928 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * channel(color.redF()) + 0.7152 * channel(color.greenF()) +
           0.0722 * channel(color.blueF());
}

double contrast(const QColor& a, const QColor& b) {
    const double la = luminance(a);
    const double lb = luminance(b);
    return (std::max(la, lb) + 0.05) / (std::min(la, lb) + 0.05);
}

}  // namespace

TEST(ProtocolStyle, ClassifiesEveryFamily) {
    EXPECT_EQ(kind_of(tcp_frame()), ProtocolKind::Tcp);
    EXPECT_EQ(kind_of(udp_frame()), ProtocolKind::Udp);
    EXPECT_EQ(kind_of(icmp_frame()), ProtocolKind::Icmp);
    constexpr std::uint8_t gre = 47;
    EXPECT_EQ(kind_of(ethernet(ether_type::ipv4, ipv4({}, gre, Bytes(8, 0)))), ProtocolKind::Ipv4);
    EXPECT_EQ(kind_of(ethernet(ether_type::arp, Bytes(28, 0))), ProtocolKind::Arp);
    EXPECT_EQ(kind_of(ethernet(ether_type::ipv6, Bytes(40, 0))), ProtocolKind::Other);
    EXPECT_EQ(kind_of(Bytes(10, 0xff)), ProtocolKind::Malformed);
}

TEST(ProtocolStyle, OnlyOtherIsLeftUntinted) {
    for (const ColorScheme scheme : {ColorScheme::Light, ColorScheme::Dark}) {
        EXPECT_FALSE(rowBackground(ProtocolKind::Other, scheme).isValid());
        EXPECT_FALSE(rowForeground(ProtocolKind::Other, scheme).isValid());
        for (const ProtocolKind kind : tinted_kinds) {
            EXPECT_TRUE(rowBackground(kind, scheme).isValid());
            EXPECT_TRUE(rowForeground(kind, scheme).isValid());
        }
    }
}

TEST(ProtocolStyle, TintedRowsAreReadable) {
    // WCAG AA asks for 4.5:1 between normal text and its background.
    for (const ColorScheme scheme : {ColorScheme::Light, ColorScheme::Dark}) {
        for (const ProtocolKind kind : tinted_kinds) {
            EXPECT_GE(contrast(rowBackground(kind, scheme), rowForeground(kind, scheme)), 4.5)
                << static_cast<int>(kind) << (scheme == ColorScheme::Dark ? " dark" : " light");
        }
    }
}

TEST(ProtocolStyle, FamiliesHaveDistinctColors) {
    for (const ColorScheme scheme : {ColorScheme::Light, ColorScheme::Dark}) {
        for (std::size_t i = 0; i < tinted_kinds.size(); ++i) {
            for (std::size_t j = i + 1; j < tinted_kinds.size(); ++j) {
                EXPECT_NE(rowBackground(tinted_kinds[i], scheme),
                          rowBackground(tinted_kinds[j], scheme));
                EXPECT_NE(accentColor(tinted_kinds[i]), accentColor(tinted_kinds[j]));
            }
        }
    }
}

TEST(ElapsedTime, Formats) {
    EXPECT_EQ(formatElapsed(0s), QStringLiteral("00:00"));
    EXPECT_EQ(formatElapsed(65s), QStringLiteral("01:05"));
    EXPECT_EQ(formatElapsed(3599s), QStringLiteral("59:59"));
    EXPECT_EQ(formatElapsed(3600s), QStringLiteral("1:00:00"));
    EXPECT_EQ(formatElapsed(36000s + 61s), QStringLiteral("10:01:01"));
    EXPECT_EQ(formatElapsed(-5s), QStringLiteral("00:00"));
}
