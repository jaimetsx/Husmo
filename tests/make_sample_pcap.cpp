// Writes a small synthetic capture covering every case husmo-cli displays:
// TCP, UDP, ICMP, an unsupported EtherType, an unsupported IP protocol, a
// fragment, a malformed packet and a truncated one. No real traffic involved.

#include "husmo/pcap_file.hpp"

#include "support/packet_builder.hpp"

#include <cstdio>
#include <vector>

using namespace husmo;
using namespace husmo::test;

namespace {

std::vector<PacketRecord> sample_records() {
    const Ipv4Spec out{};
    const Ipv4Spec in{.source = out.destination, .destination = out.source};
    const Ipv4Spec dns_query{.destination = {{192, 168, 1, 1}}};
    const Ipv4Spec dns_reply{.source = {{192, 168, 1, 1}}, .destination = out.source};
    const Bytes http_request{'G', 'E', 'T', ' ', '/', ' ', 'H', 'T', 'T', 'P', '/', '1', '.', '1'};

    Bytes malformed = tcp_frame(out, {.flags = tcp_flag::ack});
    malformed[ethernet_header_size + ipv4_min_header_size + 12] = 0x30;  // TCP data offset 3

    // As if captured with a 96-byte snapshot length.
    PacketRecord truncated = make_record(udp_frame(out, 50000, 9999, Bytes(400, 0x55)));
    truncated.data.resize(96);

    std::vector<PacketRecord> records;
    for (Bytes& frame : std::vector<Bytes>{
             ethernet(ether_type::arp, Bytes(28, 0)),
             udp_frame(dns_query, 53001, 53, Bytes(30, 0x01)),
             udp_frame(dns_reply, 53, 53001, Bytes(46, 0x02)),
             tcp_frame(out, {.flags = tcp_flag::syn}),
             tcp_frame(in, {.source_port = 443,
                            .destination_port = 51234,
                            .sequence_number = 5000,
                            .acknowledgment_number = 1001,
                            .flags = tcp_flag::syn | tcp_flag::ack}),
             tcp_frame(out, {.sequence_number = 1001,
                             .acknowledgment_number = 5001,
                             .flags = tcp_flag::ack}),
             tcp_frame(out,
                       {.sequence_number = 1001,
                        .acknowledgment_number = 5001,
                        .flags = tcp_flag::psh | tcp_flag::ack},
                       http_request),
             icmp_frame(out, icmp_type::echo_request, 1, 1, Bytes(32, 0x61)),
             icmp_frame(in, icmp_type::echo_reply, 1, 1, Bytes(32, 0x61)),
             ethernet(ether_type::ipv4,
                      ipv4({.fragment_offset = 185}, ip_protocol::udp, Bytes(64, 0))),
             ethernet(ether_type::ipv4, ipv4(out, 47, Bytes(8, 0))),
             ethernet(ether_type::ipv6, Bytes(40, 0)),
             malformed,
         }) {
        records.push_back(make_record(std::move(frame)));
    }
    records.push_back(std::move(truncated));
    return records;
}

}  // namespace

int main(int argc, char* argv[]) {
    if (argc != 2) {
        std::fputs("usage: husmo-make-sample <output.pcap>\n", stderr);
        return 2;
    }
    auto writer = PcapWriter::create_file(argv[1]);
    if (!writer) {
        std::fprintf(stderr, "cannot create %s\n", argv[1]);
        return 1;
    }

    constexpr std::int64_t start_seconds = 1767225600;  // 2026-01-01T00:00:00Z
    constexpr std::uint32_t step_nanoseconds = 1'250'000;
    std::uint32_t nanoseconds = 0;
    for (PacketRecord& record : sample_records()) {
        record.timestamp = {.seconds = start_seconds, .nanoseconds = nanoseconds};
        nanoseconds += step_nanoseconds;
        if (!writer->write(record)) {
            std::fputs("write failed\n", stderr);
            return 1;
        }
    }
    return 0;
}
