#pragma once

#include "husmo/packet.hpp"
#include "husmo/result.hpp"

#include <memory>
#include <optional>
#include <string>
#include <vector>

struct pcap;  // from <pcap.h>, kept out of this header

namespace husmo::capture {

struct InterfaceInfo {
    std::string name;           // device name used to open it, e.g. \Device\NPF_{...}
    std::string description;    // as reported by Npcap
    std::string friendly_name;  // Windows name such as "Wi-Fi"; may be empty
    std::vector<std::string> ipv4_addresses;
    bool loopback = false;
};

enum class CaptureErrorKind {
    NpcapNotFound,
    ListFailed,
    OpenFailed,
    NotEthernet,  // only Ethernet link layers are decoded for now
    ReadFailed,
};

struct CaptureError {
    CaptureErrorKind kind;
    std::string detail;  // message from Npcap, in English; may be empty
};

// Loads wpcap.dll from the Npcap installation folder. Safe to call often;
// the work happens once.
[[nodiscard]] bool npcap_available() noexcept;

[[nodiscard]] Result<std::vector<InterfaceInfo>, CaptureError> list_interfaces();

// An open, active capture on one interface. Not promiscuous: it sees traffic
// to and from this machine plus broadcast and multicast.
class LiveCapture {
public:
    [[nodiscard]] static Result<LiveCapture, CaptureError> open(const std::string& interface_name);

    // Waits up to read_timeout for a packet; std::nullopt if none arrived.
    [[nodiscard]] Result<std::optional<PacketRecord>, CaptureError> next();

    static constexpr int read_timeout_ms = 250;
    static constexpr int snap_length = 65535;

private:
    struct PcapCloser {
        void operator()(::pcap* handle) const noexcept;
    };
    using Handle = std::unique_ptr<::pcap, PcapCloser>;

    explicit LiveCapture(Handle handle) noexcept;

    Handle handle_;
};

}  // namespace husmo::capture
