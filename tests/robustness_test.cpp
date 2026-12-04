// Feeds truncated and randomly corrupted frames through the whole decode and
// format pipeline. Under AddressSanitizer any out-of-bounds read fails the test.

#include "husmo/decoder.hpp"
#include "husmo/format.hpp"

#include "support/packet_builder.hpp"

#include <gtest/gtest.h>

#include <random>

using namespace husmo;
using namespace husmo::test;

namespace {

std::vector<Bytes> sample_frames() {
    const Bytes payload{'h', 'u', 's', 'm', 'o'};
    Bytes vlan_frame{0x02, 0, 0, 0, 0, 0x02, 0x02, 0, 0, 0, 0, 0x01, 0x81, 0x00, 0x00, 0x0a, 0x08, 0x00};
    const Bytes ip = ipv4({}, ip_protocol::tcp, tcp({}, {}, payload));
    vlan_frame.insert(vlan_frame.end(), ip.begin(), ip.end());
    return {
        tcp_frame({}, {}, payload),
        udp_frame({}, 5353, 53, payload),
        icmp_frame({}, icmp_type::echo_request, 1, 1, payload),
        ethernet(ether_type::arp, Bytes(28, 0)),
        vlan_frame,
    };
}

void decode_and_format(ByteSpan frame) {
    PacketRecord record;
    record.data.assign(frame.begin(), frame.end());
    record.original_length = static_cast<std::uint32_t>(frame.size());
    for (const Language language : {Language::English, Language::Spanish}) {
        const DecodedPacket packet = decode_ethernet(record.data);
        EXPECT_FALSE(format_summary(record, packet, {.language = language}).empty());
    }
}

}  // namespace

TEST(Robustness, EveryPrefixOfValidFrames) {
    for (const Bytes& frame : sample_frames()) {
        for (std::size_t size = 0; size <= frame.size(); ++size) {
            decode_and_format(ByteSpan(frame).first(size));
        }
    }
}

TEST(Robustness, RandomlyCorruptedFrames) {
    std::mt19937 rng(20261204);  // fixed seed: failures are reproducible
    const auto frames = sample_frames();
    for (int round = 0; round < 20000; ++round) {
        Bytes frame = frames[static_cast<std::size_t>(round) % frames.size()];
        const int corruptions = std::uniform_int_distribution<int>(1, 6)(rng);
        for (int i = 0; i < corruptions; ++i) {
            const std::size_t index =
                std::uniform_int_distribution<std::size_t>(0, frame.size() - 1)(rng);
            frame[index] = static_cast<std::uint8_t>(std::uniform_int_distribution<int>(0, 255)(rng));
        }
        frame.resize(std::uniform_int_distribution<std::size_t>(0, frame.size())(rng));
        decode_and_format(frame);
    }
}

TEST(Robustness, RandomBytes) {
    std::mt19937 rng(42);
    for (int round = 0; round < 5000; ++round) {
        Bytes frame(std::uniform_int_distribution<std::size_t>(0, 96)(rng));
        for (auto& byte : frame) {
            byte = static_cast<std::uint8_t>(std::uniform_int_distribution<int>(0, 255)(rng));
        }
        decode_and_format(frame);
    }
}
