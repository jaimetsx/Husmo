#pragma once

#include "husmo/i18n.hpp"
#include "husmo/result.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <string>

namespace husmo::cli {

enum class Command { Help, Version, List, Capture, Read };

struct Options {
    Command command = Command::Help;
    std::optional<Language> language;  // empty: use the system language
    std::string interface;             // capture: index from `list` or device name
    std::string file;                  // read: path, UTF-8
    std::optional<std::uint64_t> count;
    bool detail = false;  // print every layer and a hex dump of each packet
};

enum class ArgumentError {
    UnknownCommand,
    UnknownOption,
    MissingValue,
    InvalidLanguage,
    InvalidCount,
    MissingInterface,
    MissingFile,
    UnexpectedArgument,
};

struct ArgumentProblem {
    ArgumentError error;
    std::string argument;  // the offending argument, if any
    // Language requested so far, so the error can be shown in it.
    std::optional<Language> language;
};

// Parses the arguments after the program name (UTF-8). Options may appear
// anywhere: husmo-cli [--lang en|es] <command> [arguments] [-c N] [-d]
[[nodiscard]] Result<Options, ArgumentProblem> parse_command_line(
    std::span<const std::string> arguments);

}  // namespace husmo::cli
