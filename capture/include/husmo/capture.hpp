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
    InvalidFilter,  // the BPF expression does not compile
};

struct CaptureError {
    CaptureErrorKind kind;
    std::string detail;  // message from Npcap, in English; may be empty
};

// Loads wpcap.dll from the Npcap installation folder. Safe to call often;
// the work happens once.
[[nodiscard]] bool npcap_available() noexcept;

[[nodiscard]] Result<std::vector<InterfaceInfo>, CaptureError> list_interfaces();

// A BPF capture filter (tcpdump syntax, such as "tcp port 443"), compiled for
// Ethernet frames. Compiling needs Npcap but no interface and no
// administrator rights, so it doubles as a syntax check.
class PacketFilter {
public:
    [[nodiscard]] static Result<PacketFilter, CaptureError> compile(const std::string& expression);

    PacketFilter(PacketFilter&&) noexcept;
    PacketFilter& operator=(PacketFilter&&) noexcept;
    ~PacketFilter();

    // Whether the filter accepts the frame, as the driver would at capture time.
    [[nodiscard]] bool matches(const PacketRecord& record) const noexcept;

private:
    struct Program;  // the compiled bpf_program, freed by its destructor

    explicit PacketFilter(std::unique_ptr<Program> program) noexcept;

    std::unique_ptr<Program> program_;
};

// Anything that produces packets one at a time, such as a live capture.
class PacketSource {
public:
    virtual ~PacketSource() = default;

    // Waits a short while for a packet; std::nullopt if none arrived. An
    // error ends the source: next() is not called again after one.
    [[nodiscard]] virtual Result<std::optional<PacketRecord>, CaptureError> next() = 0;

protected:
    PacketSource() = default;
    PacketSource(const PacketSource&) = default;
    PacketSource(PacketSource&&) = default;
    PacketSource& operator=(const PacketSource&) = default;
    PacketSource& operator=(PacketSource&&) = default;
};

// An open, active capture on one interface. Not promiscuous: it sees traffic
// to and from this machine plus broadcast and multicast.
class LiveCapture final : public PacketSource {
public:
    // An empty `filter` captures everything. Otherwise the BPF filter runs in
    // the driver, so rejected packets never reach husmo.
    [[nodiscard]] static Result<LiveCapture, CaptureError> open(const std::string& interface_name,
                                                                const std::string& filter = {});

    // Waits up to read_timeout for a packet; std::nullopt if none arrived.
    [[nodiscard]] Result<std::optional<PacketRecord>, CaptureError> next() override;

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
