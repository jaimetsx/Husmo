#pragma once

#include "husmo/i18n.hpp"

#include <format>
#include <string>
#include <string_view>

namespace husmo::cli {

// Texts shown by husmo-cli. Entries containing {} are std::format strings.
enum class Message {
    Usage,               // {} = version
    VersionLine,         // {} = version
    SeeHelp,
    UnknownCommand,      // {} = argument
    UnknownOption,       // {} = argument
    MissingValue,        // {} = option
    InvalidLanguage,     // {} = argument
    InvalidCount,        // {} = argument
    MissingInterface,
    MissingFile,
    UnexpectedArgument,  // {} = argument
    NpcapNotFound,
    ListFailed,          // {} = detail
    NoInterfaces,
    Loopback,
    NoAddress,
    InterfaceNotFound,   // {} = argument
    OpenFailed,          // {} = interface, {} = detail
    NotEthernet,         // {} = interface
    CaptureFailed,       // {} = detail
    InvalidFilter,       // {} = detail
    InterfaceStopped,    // {} = interface, {} = detail
    CapturingOn,         // {} = interface
    Summary,             // {} = packets, {} = malformed
    FileCannotOpen,      // {} = file
    FileReadFailed,      // {} = file
    FileNotPcap,         // {} = file
    FileTruncatedHeader, // {} = file
    FileBadVersion,      // {} = file
    FileNotEthernet,     // {} = file
    FileTruncatedPacket, // {} = file, {} = packet number
    FilePacketTooLarge,  // {} = file, {} = packet number
    Count_,              // number of entries; keep last
};

[[nodiscard]] std::string_view message(Message id, Language language) noexcept;

template <typename... Args>
[[nodiscard]] std::string format_message(Message id, Language language, const Args&... args) {
    return std::vformat(message(id, language), std::make_format_args(args...));
}

}  // namespace husmo::cli
