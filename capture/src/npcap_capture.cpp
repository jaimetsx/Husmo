#include "husmo/capture.hpp"

#include "husmo/ipv4.hpp"

#include <winsock2.h>
#include <windows.h>
#include <iphlpapi.h>

#include <pcap.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <cwchar>
#include <string_view>
#include <utility>

namespace husmo::capture {

namespace {

// Loads wpcap.dll by full path from %SystemRoot%\System32\Npcap. Loading it
// by bare name would let a DLL planted next to the executable be picked up.
// Once loaded, the delay-load helper reuses this module for every pcap call.
[[nodiscard]] bool load_wpcap() noexcept {
    std::array<wchar_t, MAX_PATH> path{};
    const UINT length = GetSystemDirectoryW(path.data(), static_cast<UINT>(path.size()));
    if (length == 0 || length >= path.size()) {
        return false;
    }
    if (wcscat_s(path.data(), path.size(), L"\\Npcap\\wpcap.dll") != 0) {
        return false;
    }
    // Search the DLL's own folder for its dependencies (Packet.dll).
    const HMODULE module = LoadLibraryExW(
        path.data(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (module == nullptr) {
        return false;
    }
    // Ask for UTF-8 in names, descriptions and error messages. Older Npcap
    // versions lack pcap_init; calling a missing delay-loaded function would
    // raise an exception, so check first. They still work, with local code
    // page text.
    if (GetProcAddress(module, "pcap_init") != nullptr) {
        std::array<char, PCAP_ERRBUF_SIZE> error{};
        (void)pcap_init(PCAP_CHAR_ENC_UTF_8, error.data());
    }
    return true;
}

[[nodiscard]] std::string to_utf8(std::wstring_view text) {
    if (text.empty()) {
        return {};
    }
    const int input_length = static_cast<int>(text.size());
    const int size =
        WideCharToMultiByte(CP_UTF8, 0, text.data(), input_length, nullptr, 0, nullptr, nullptr);
    if (size <= 0) {
        return {};
    }
    std::string result(static_cast<std::size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), input_length, result.data(), size, nullptr,
                        nullptr);
    return result;
}

struct AdapterName {
    std::string guid;  // e.g. "{4D36E972-...}"
    std::string friendly_name;
};

// Windows' own adapter names ("Ethernet", "Wi-Fi"). Npcap device names embed
// the adapter GUID, which is how the two lists are matched.
[[nodiscard]] std::vector<AdapterName> windows_adapter_names() {
    constexpr ULONG flags = GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST |
                            GAA_FLAG_SKIP_DNS_SERVER | GAA_FLAG_SKIP_UNICAST;
    ULONG size = 16 * 1024;
    std::vector<IP_ADAPTER_ADDRESSES> buffer;
    ULONG status = ERROR_BUFFER_OVERFLOW;
    for (int attempt = 0; attempt < 3 && status == ERROR_BUFFER_OVERFLOW; ++attempt) {
        buffer.resize(size / sizeof(IP_ADAPTER_ADDRESSES) + 1);
        size = static_cast<ULONG>(buffer.size() * sizeof(IP_ADAPTER_ADDRESSES));
        status = GetAdaptersAddresses(AF_UNSPEC, flags, nullptr, buffer.data(), &size);
    }

    std::vector<AdapterName> names;
    if (status != NO_ERROR) {
        return names;  // friendly names are optional
    }
    for (const IP_ADAPTER_ADDRESSES* adapter = buffer.data(); adapter != nullptr;
         adapter = adapter->Next) {
        if (adapter->AdapterName != nullptr && adapter->FriendlyName != nullptr) {
            names.push_back({adapter->AdapterName, to_utf8(adapter->FriendlyName)});
        }
    }
    return names;
}

[[nodiscard]] std::string friendly_name_for(std::string_view device_name,
                                            const std::vector<AdapterName>& adapters) {
    for (const AdapterName& adapter : adapters) {
        if (!adapter.guid.empty() && device_name.ends_with(adapter.guid)) {
            return adapter.friendly_name;
        }
    }
    return {};
}

[[nodiscard]] std::vector<std::string> ipv4_addresses(const pcap_addr* address) {
    std::vector<std::string> result;
    for (; address != nullptr; address = address->next) {
        if (address->addr == nullptr || address->addr->sa_family != AF_INET) {
            continue;
        }
        const auto* ipv4 = reinterpret_cast<const sockaddr_in*>(address->addr);
        Ipv4Address parsed;
        std::memcpy(parsed.octets.data(), &ipv4->sin_addr, parsed.octets.size());
        result.push_back(to_string(parsed));
    }
    return result;
}

struct DeviceListDeleter {
    void operator()(pcap_if_t* devices) const noexcept { pcap_freealldevs(devices); }
};

struct DeadCloser {
    void operator()(pcap_t* handle) const noexcept { pcap_close(handle); }
};

// Compiles `expression` into `program` for the link layer of `handle`. The
// netmask is only used by "ip broadcast", which husmo does not need.
[[nodiscard]] std::optional<CaptureError> compile_into(pcap_t* handle, const std::string& expression,
                                                       bpf_program& program) {
    constexpr int optimize = 1;
    if (pcap_compile(handle, &program, expression.c_str(), optimize, PCAP_NETMASK_UNKNOWN) != 0) {
        return CaptureError{CaptureErrorKind::InvalidFilter, pcap_geterr(handle)};
    }
    return std::nullopt;
}

}  // namespace

bool npcap_available() noexcept {
    static const bool loaded = load_wpcap();
    return loaded;
}

Result<std::vector<InterfaceInfo>, CaptureError> list_interfaces() {
    if (!npcap_available()) {
        return CaptureError{CaptureErrorKind::NpcapNotFound, {}};
    }

    std::array<char, PCAP_ERRBUF_SIZE> error{};
    pcap_if_t* raw_devices = nullptr;
    if (pcap_findalldevs(&raw_devices, error.data()) != 0) {
        return CaptureError{CaptureErrorKind::ListFailed, error.data()};
    }
    const std::unique_ptr<pcap_if_t, DeviceListDeleter> devices(raw_devices);

    const std::vector<AdapterName> adapters = windows_adapter_names();
    std::vector<InterfaceInfo> interfaces;
    for (const pcap_if_t* device = devices.get(); device != nullptr; device = device->next) {
        InterfaceInfo info;
        info.name = device->name != nullptr ? device->name : "";
        info.description = device->description != nullptr ? device->description : "";
        info.friendly_name = friendly_name_for(info.name, adapters);
        info.ipv4_addresses = ipv4_addresses(device->addresses);
        info.loopback = (device->flags & PCAP_IF_LOOPBACK) != 0;
        interfaces.push_back(std::move(info));
    }
    return interfaces;
}

void LiveCapture::PcapCloser::operator()(::pcap* handle) const noexcept {
    pcap_close(handle);
}

struct PacketFilter::Program {
    Program() = default;
    Program(const Program&) = delete;
    Program& operator=(const Program&) = delete;
    // Safe on a zeroed program too: pcap_freecode ignores missing instructions.
    ~Program() { pcap_freecode(&code); }

    bpf_program code{};
};

PacketFilter::PacketFilter(std::unique_ptr<Program> program) noexcept
    : program_(std::move(program)) {}
PacketFilter::PacketFilter(PacketFilter&&) noexcept = default;
PacketFilter& PacketFilter::operator=(PacketFilter&&) noexcept = default;
PacketFilter::~PacketFilter() = default;

Result<PacketFilter, CaptureError> PacketFilter::compile(const std::string& expression) {
    if (!npcap_available()) {
        return CaptureError{CaptureErrorKind::NpcapNotFound, {}};
    }
    // A "dead" handle stands for a link type without any device behind it.
    const std::unique_ptr<pcap_t, DeadCloser> dead(
        pcap_open_dead(DLT_EN10MB, LiveCapture::snap_length));
    if (!dead) {
        return CaptureError{CaptureErrorKind::InvalidFilter, {}};
    }
    auto program = std::make_unique<Program>();
    if (auto error = compile_into(dead.get(), expression, program->code)) {
        return std::move(*error);
    }
    return PacketFilter(std::move(program));
}

bool PacketFilter::matches(const PacketRecord& record) const noexcept {
    pcap_pkthdr header{};
    header.caplen = static_cast<bpf_u_int32>(
        std::min<std::size_t>(record.data.size(), LiveCapture::snap_length));
    header.len = std::max(record.original_length, header.caplen);
    return pcap_offline_filter(&program_->code, &header, record.data.data()) != 0;
}

LiveCapture::LiveCapture(Handle handle) noexcept : handle_(std::move(handle)) {}

Result<LiveCapture, CaptureError> LiveCapture::open(const std::string& interface_name,
                                                    const std::string& filter) {
    if (!npcap_available()) {
        return CaptureError{CaptureErrorKind::NpcapNotFound, {}};
    }

    std::array<char, PCAP_ERRBUF_SIZE> error{};
    Handle handle(pcap_create(interface_name.c_str(), error.data()));
    if (!handle) {
        return CaptureError{CaptureErrorKind::OpenFailed, error.data()};
    }
    pcap_t* raw = handle.get();
    pcap_set_snaplen(raw, snap_length);
    pcap_set_promisc(raw, 0);
    pcap_set_timeout(raw, read_timeout_ms);
    // Deliver packets as they arrive instead of buffering them.
    pcap_set_immediate_mode(raw, 1);

    const int status = pcap_activate(raw);
    if (status < 0) {
        std::string detail = pcap_statustostr(status);
        if (const char* message = pcap_geterr(raw); message != nullptr && *message != '\0') {
            detail = message;
        }
        return CaptureError{CaptureErrorKind::OpenFailed, std::move(detail)};
    }
    if (pcap_datalink(raw) != DLT_EN10MB) {
        return CaptureError{CaptureErrorKind::NotEthernet, {}};
    }
    if (!filter.empty()) {
        bpf_program program{};
        if (auto problem = compile_into(raw, filter, program)) {
            return std::move(*problem);
        }
        const int set = pcap_setfilter(raw, &program);
        pcap_freecode(&program);  // the driver keeps its own copy
        if (set != 0) {
            return CaptureError{CaptureErrorKind::InvalidFilter, pcap_geterr(raw)};
        }
    }
    return LiveCapture(std::move(handle));
}

Result<std::optional<PacketRecord>, CaptureError> LiveCapture::next() {
    pcap_pkthdr* header = nullptr;
    const u_char* data = nullptr;
    const int status = pcap_next_ex(handle_.get(), &header, &data);
    if (status == 0) {
        return std::optional<PacketRecord>{};  // read timeout expired
    }
    if (status < 0 || header == nullptr || data == nullptr) {
        return CaptureError{CaptureErrorKind::ReadFailed, pcap_geterr(handle_.get())};
    }

    // caplen never exceeds the snapshot length, but checking costs nothing.
    const std::uint32_t captured = std::min<std::uint32_t>(header->caplen, snap_length);
    constexpr long max_microseconds = 999'999;
    PacketRecord record;
    record.timestamp.seconds = header->ts.tv_sec;
    record.timestamp.nanoseconds =
        static_cast<std::uint32_t>(std::clamp(header->ts.tv_usec, 0L, max_microseconds)) * 1000;
    record.original_length = std::max(header->len, captured);
    record.data.assign(data, data + captured);
    return std::optional<PacketRecord>{std::move(record)};
}

}  // namespace husmo::capture
