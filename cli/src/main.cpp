#include "command_line.hpp"
#include "messages.hpp"

#include "husmo/capture.hpp"
#include "husmo/decoder.hpp"
#include "husmo/detail.hpp"
#include "husmo/format.hpp"
#include "husmo/hex_dump.hpp"
#include "husmo/pcap_file.hpp"
#include "husmo/version.hpp"

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <charconv>
#include <chrono>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {

using namespace husmo;
using cli::Message;

constexpr int exit_success = 0;
constexpr int exit_failure = 1;
constexpr int exit_usage = 2;

std::atomic<bool> stop_requested{false};

// Runs on a separate thread created by Windows when Ctrl+C is pressed.
BOOL WINAPI on_console_event(DWORD event) {
    if (event == CTRL_C_EVENT || event == CTRL_BREAK_EVENT) {
        stop_requested = true;
        return TRUE;  // handled: do not terminate the process
    }
    return FALSE;
}

// Switches console output to UTF-8 and restores the previous code page on
// exit; otherwise the change would outlive the program in that console.
class Utf8Console {
public:
    Utf8Console() noexcept : previous_(GetConsoleOutputCP()) { SetConsoleOutputCP(CP_UTF8); }
    ~Utf8Console() {
        if (previous_ != 0) {
            SetConsoleOutputCP(previous_);
        }
    }
    Utf8Console(const Utf8Console&) = delete;
    Utf8Console& operator=(const Utf8Console&) = delete;

private:
    UINT previous_;
};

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

[[nodiscard]] std::filesystem::path path_from_utf8(std::string_view text) {
    return std::filesystem::path(std::u8string(text.begin(), text.end()));
}

[[nodiscard]] Language system_language() noexcept {
    return PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_SPANISH ? Language::Spanish
                                                                      : Language::English;
}

[[nodiscard]] const std::chrono::time_zone* local_time_zone() noexcept {
    try {
        return std::chrono::current_zone();
    } catch (...) {
        return nullptr;  // no time zone database: show UTC
    }
}

void print_line(std::FILE* stream, std::string_view text) {
    std::fwrite(text.data(), 1, text.size(), stream);
    std::fputc('\n', stream);
}

void print_error(std::string_view text) {
    print_line(stderr, std::string("husmo-cli: ").append(text));
}

// Decodes, prints and counts packets.
class PacketPrinter {
public:
    PacketPrinter(const FormatOptions& options, bool detail) : options_(options), detail_(detail) {}

    void print(const PacketRecord& record) {
        const DecodedPacket packet = decode_ethernet(record.data);
        ++packets_;
        if (packet.failure) {
            ++malformed_;
        }
        print_line(stdout, format_summary(record, packet, options_));
        if (detail_) {
            print_detail(record);
        }
    }

    [[nodiscard]] std::uint64_t packets() const noexcept { return packets_; }

    // Goes to stderr so that stdout holds only the packets.
    void print_summary() const {
        std::fflush(stdout);
        print_line(stderr, cli::format_message(Message::Summary, options_.language, packets_,
                                               malformed_));
    }

private:
    // Every layer indented under the summary line, then the bytes, then a
    // blank line before the next packet.
    void print_detail(const PacketRecord& record) const {
        for (const std::string& line : detail_lines(dissect(record.data, options_.language))) {
            print_line(stdout, "    " + line);
        }
        for (const std::string& line : hex_dump(record.data)) {
            print_line(stdout, "    " + line);
        }
        print_line(stdout, "");
    }

    FormatOptions options_;
    bool detail_ = false;
    std::uint64_t packets_ = 0;
    std::uint64_t malformed_ = 0;
};

[[nodiscard]] bool reached(const std::optional<std::uint64_t>& limit, std::uint64_t value) {
    return limit && value >= *limit;
}

int report_argument_problem(const cli::ArgumentProblem& problem, Language language) {
    const auto& argument = problem.argument;
    switch (problem.error) {
    case cli::ArgumentError::UnknownCommand:
        print_error(cli::format_message(Message::UnknownCommand, language, argument));
        break;
    case cli::ArgumentError::UnknownOption:
        print_error(cli::format_message(Message::UnknownOption, language, argument));
        break;
    case cli::ArgumentError::MissingValue:
        print_error(cli::format_message(Message::MissingValue, language, argument));
        break;
    case cli::ArgumentError::InvalidLanguage:
        print_error(cli::format_message(Message::InvalidLanguage, language, argument));
        break;
    case cli::ArgumentError::InvalidCount:
        print_error(cli::format_message(Message::InvalidCount, language, argument));
        break;
    case cli::ArgumentError::MissingInterface:
        print_error(cli::message(Message::MissingInterface, language));
        break;
    case cli::ArgumentError::MissingFile:
        print_error(cli::message(Message::MissingFile, language));
        break;
    case cli::ArgumentError::UnexpectedArgument:
        print_error(cli::format_message(Message::UnexpectedArgument, language, argument));
        break;
    }
    print_line(stderr, cli::message(Message::SeeHelp, language));
    return exit_usage;
}

int report_capture_error(const capture::CaptureError& error, std::string_view interface,
                         Language language) {
    switch (error.kind) {
    case capture::CaptureErrorKind::NpcapNotFound:
        print_error(cli::message(Message::NpcapNotFound, language));
        break;
    case capture::CaptureErrorKind::ListFailed:
        print_error(cli::format_message(Message::ListFailed, language, error.detail));
        break;
    case capture::CaptureErrorKind::OpenFailed:
        print_error(cli::format_message(Message::OpenFailed, language, interface, error.detail));
        break;
    case capture::CaptureErrorKind::NotEthernet:
        print_error(cli::format_message(Message::NotEthernet, language, interface));
        break;
    case capture::CaptureErrorKind::ReadFailed:
        print_error(cli::format_message(Message::CaptureFailed, language, error.detail));
        break;
    }
    return exit_failure;
}

int report_file_error(PcapError error, std::string_view file, std::uint64_t packet_number,
                      Language language) {
    switch (error) {
    case PcapError::CannotOpen:
        print_error(cli::format_message(Message::FileCannotOpen, language, file));
        break;
    case PcapError::ReadFailed:
    case PcapError::WriteFailed:
        print_error(cli::format_message(Message::FileReadFailed, language, file));
        break;
    case PcapError::BadMagic:
        print_error(cli::format_message(Message::FileNotPcap, language, file));
        break;
    case PcapError::TruncatedHeader:
        print_error(cli::format_message(Message::FileTruncatedHeader, language, file));
        break;
    case PcapError::UnsupportedVersion:
        print_error(cli::format_message(Message::FileBadVersion, language, file));
        break;
    case PcapError::UnsupportedLinkType:
        print_error(cli::format_message(Message::FileNotEthernet, language, file));
        break;
    case PcapError::TruncatedRecord:
        print_error(cli::format_message(Message::FileTruncatedPacket, language, file, packet_number));
        break;
    case PcapError::RecordTooLarge:
        print_error(cli::format_message(Message::FilePacketTooLarge, language, file, packet_number));
        break;
    }
    return exit_failure;
}

[[nodiscard]] std::string display_name(const capture::InterfaceInfo& info) {
    if (!info.friendly_name.empty()) {
        return info.friendly_name;
    }
    return info.description.empty() ? info.name : info.description;
}

int run_list(Language language) {
    const auto interfaces = capture::list_interfaces();
    if (!interfaces) {
        return report_capture_error(interfaces.error(), {}, language);
    }
    if (interfaces->empty()) {
        print_line(stdout, cli::message(Message::NoInterfaces, language));
        return exit_success;
    }

    std::size_t number = 0;
    for (const capture::InterfaceInfo& info : *interfaces) {
        std::string addresses;
        for (const std::string& address : info.ipv4_addresses) {
            addresses += addresses.empty() ? address : ", " + address;
        }
        if (addresses.empty()) {
            addresses = cli::message(Message::NoAddress, language);
        }
        if (info.loopback) {
            addresses += std::format(", {}", cli::message(Message::Loopback, language));
        }

        print_line(stdout, std::format("{:>2}. {}  ({})", ++number, display_name(info), addresses));
        if (!info.friendly_name.empty() && !info.description.empty()) {
            print_line(stdout, std::format("    {}", info.description));
        }
        print_line(stdout, std::format("    {}", info.name));
    }
    return exit_success;
}

// Accepts the number shown by `list`, the device name or the Windows name.
[[nodiscard]] std::optional<capture::InterfaceInfo> find_interface(
    const std::vector<capture::InterfaceInfo>& interfaces, std::string_view wanted) {
    std::size_t index = 0;
    const auto [end, error] = std::from_chars(wanted.data(), wanted.data() + wanted.size(), index);
    if (error == std::errc{} && end == wanted.data() + wanted.size()) {
        if (index >= 1 && index <= interfaces.size()) {
            return interfaces[index - 1];
        }
        return std::nullopt;
    }
    const auto match = std::ranges::find_if(interfaces, [&](const capture::InterfaceInfo& info) {
        return info.name == wanted || (!info.friendly_name.empty() && info.friendly_name == wanted);
    });
    if (match == interfaces.end()) {
        return std::nullopt;
    }
    return *match;
}

int run_capture(const cli::Options& options, const FormatOptions& format) {
    const Language language = format.language;
    const auto interfaces = capture::list_interfaces();
    if (!interfaces) {
        return report_capture_error(interfaces.error(), options.interface, language);
    }
    const auto interface = find_interface(*interfaces, options.interface);
    if (!interface) {
        print_error(cli::format_message(Message::InterfaceNotFound, language, options.interface));
        return exit_failure;
    }
    const std::string name = display_name(*interface);

    auto capture = capture::LiveCapture::open(interface->name);
    if (!capture) {
        return report_capture_error(capture.error(), name, language);
    }

    print_line(stderr, cli::format_message(Message::CapturingOn, language, name));
    PacketPrinter printer(format, options.detail);
    int status = exit_success;
    while (!stop_requested && !reached(options.count, printer.packets())) {
        auto next = capture->next();
        if (!next) {
            status = report_capture_error(next.error(), name, language);
            break;
        }
        if (next->has_value()) {
            printer.print(**next);
            std::fflush(stdout);
        }
    }
    printer.print_summary();
    return status;
}

int run_read(const cli::Options& options, const FormatOptions& format) {
    const Language language = format.language;
    auto reader = PcapReader::open_file(path_from_utf8(options.file));
    if (!reader) {
        return report_file_error(reader.error(), options.file, 0, language);
    }

    PacketPrinter printer(format, options.detail);
    int status = exit_success;
    while (!stop_requested && !reached(options.count, printer.packets())) {
        auto next = reader->next();
        if (!next) {
            std::fflush(stdout);
            status = report_file_error(next.error(), options.file, printer.packets() + 1, language);
            break;
        }
        if (!next->has_value()) {
            break;  // end of file
        }
        printer.print(**next);
    }
    printer.print_summary();
    return status;
}

int run(const std::vector<std::string>& arguments) {
    const auto parsed = cli::parse_command_line(arguments);
    if (!parsed) {
        return report_argument_problem(parsed.error(),
                                       parsed.error().language.value_or(system_language()));
    }
    const cli::Options& options = *parsed;
    const FormatOptions format{
        .language = options.language.value_or(system_language()),
        .time_zone = local_time_zone(),
    };

    switch (options.command) {
    case cli::Command::Help:
        std::fputs(cli::format_message(Message::Usage, format.language, version()).c_str(), stdout);
        return exit_success;
    case cli::Command::Version:
        print_line(stdout, cli::format_message(Message::VersionLine, format.language, version()));
        return exit_success;
    case cli::Command::List:
        return run_list(format.language);
    case cli::Command::Capture:
        return run_capture(options, format);
    case cli::Command::Read:
        return run_read(options, format);
    }
    return exit_usage;
}

}  // namespace

// wmain receives the arguments as UTF-16, so paths with any characters work.
int wmain(int argc, wchar_t* argv[]) {
    const Utf8Console console;
    SetConsoleCtrlHandler(on_console_event, TRUE);
    try {
        std::vector<std::string> arguments;
        for (int i = 1; i < argc; ++i) {
            arguments.push_back(to_utf8(argv[i]));
        }
        return run(arguments);
    } catch (const std::exception& error) {
        print_error(error.what());
        return exit_failure;
    }
}
