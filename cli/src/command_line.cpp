#include "command_line.hpp"

#include <charconv>
#include <string_view>
#include <vector>

namespace husmo::cli {

namespace {

[[nodiscard]] std::optional<std::uint64_t> parse_count(std::string_view text) noexcept {
    std::uint64_t value = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (error != std::errc{} || end != text.data() + text.size() || value == 0) {
        return std::nullopt;
    }
    return value;
}

[[nodiscard]] std::optional<Command> parse_command(std::string_view name) noexcept {
    if (name == "list") return Command::List;
    if (name == "capture") return Command::Capture;
    if (name == "read") return Command::Read;
    if (name == "help") return Command::Help;
    return std::nullopt;
}

}  // namespace

Result<Options, ArgumentProblem> parse_command_line(std::span<const std::string> arguments) {
    Options options;
    std::vector<std::string_view> positional;
    bool help_requested = false;
    bool version_requested = false;

    const auto problem = [&](ArgumentError error, std::string_view argument = {}) {
        return ArgumentProblem{error, std::string(argument), options.language};
    };

    for (std::size_t i = 0; i < arguments.size(); ++i) {
        const std::string_view argument = arguments[i];

        // Splits "--name=value"; otherwise the value is the next argument.
        std::string_view name = argument;
        std::optional<std::string_view> inline_value;
        if (argument.starts_with("--")) {
            if (const auto equals = argument.find('='); equals != std::string_view::npos) {
                name = argument.substr(0, equals);
                inline_value = argument.substr(equals + 1);
            }
        }
        const auto take_value = [&]() -> std::optional<std::string_view> {
            if (inline_value) {
                return inline_value;
            }
            if (i + 1 < arguments.size()) {
                return std::string_view(arguments[++i]);
            }
            return std::nullopt;
        };

        if (name == "-h" || name == "--help") {
            help_requested = true;
        } else if (name == "-V" || name == "--version") {
            version_requested = true;
        } else if (name == "--lang") {
            const auto value = take_value();
            if (!value) {
                return problem(ArgumentError::MissingValue, name);
            }
            options.language = parse_language(*value);
            if (!options.language) {
                return problem(ArgumentError::InvalidLanguage, *value);
            }
        } else if (name == "-c" || name == "--count") {
            const auto value = take_value();
            if (!value) {
                return problem(ArgumentError::MissingValue, name);
            }
            options.count = parse_count(*value);
            if (!options.count) {
                return problem(ArgumentError::InvalidCount, *value);
            }
        } else if (name == "-f" || name == "--filter") {
            const auto value = take_value();
            if (!value) {
                return problem(ArgumentError::MissingValue, name);
            }
            options.filter = std::string(*value);
        } else if (name == "-d" || name == "--detail") {
            options.detail = true;
        } else if (argument.size() > 1 && argument.starts_with('-')) {
            return problem(ArgumentError::UnknownOption, argument);
        } else {
            positional.push_back(argument);
        }
    }

    if (help_requested) {
        options.command = Command::Help;
        return options;
    }
    if (version_requested) {
        options.command = Command::Version;
        return options;
    }
    if (positional.empty()) {
        options.command = Command::Help;
        return options;
    }

    const auto command = parse_command(positional.front());
    if (!command) {
        return problem(ArgumentError::UnknownCommand, positional.front());
    }
    options.command = *command;

    std::size_t expected_arguments = 0;
    switch (options.command) {
    case Command::Capture:
        if (positional.size() < 2) {
            return problem(ArgumentError::MissingInterface);
        }
        for (std::size_t i = 1; i < positional.size(); ++i) {
            options.interfaces.emplace_back(positional[i]);
        }
        expected_arguments = positional.size() - 1;
        break;
    case Command::Read:
        if (positional.size() < 2) {
            return problem(ArgumentError::MissingFile);
        }
        options.file = positional[1];
        expected_arguments = 1;
        break;
    default:
        break;
    }
    if (positional.size() > expected_arguments + 1) {
        return problem(ArgumentError::UnexpectedArgument, positional[expected_arguments + 1]);
    }
    return options;
}

}  // namespace husmo::cli
