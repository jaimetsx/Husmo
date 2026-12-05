#include "command_line.hpp"
#include "messages.hpp"

#include <gtest/gtest.h>

#include <string>
#include <vector>

using namespace husmo;
using namespace husmo::cli;

namespace {

Result<Options, ArgumentProblem> parse(std::vector<std::string> arguments) {
    return parse_command_line(arguments);
}

void expect_problem(std::vector<std::string> arguments, ArgumentError expected) {
    const auto result = parse(std::move(arguments));
    ASSERT_FALSE(result);
    EXPECT_EQ(result.error().error, expected);
}

}  // namespace

TEST(CommandLine, NoArgumentsShowsHelp) {
    const auto options = parse({});
    ASSERT_TRUE(options);
    EXPECT_EQ(options->command, Command::Help);
}

TEST(CommandLine, List) {
    const auto options = parse({"list"});
    ASSERT_TRUE(options);
    EXPECT_EQ(options->command, Command::List);
    EXPECT_FALSE(options->language);
}

TEST(CommandLine, CaptureWithCountAndLanguageInAnyOrder) {
    const auto options = parse({"-c", "10", "capture", "2", "--lang=es"});
    ASSERT_TRUE(options);
    EXPECT_EQ(options->command, Command::Capture);
    EXPECT_EQ(options->interfaces, std::vector<std::string>{"2"});
    EXPECT_EQ(options->count, 10u);
    EXPECT_EQ(options->language, Language::Spanish);
}

TEST(CommandLine, DetailIsOffByDefault) {
    const auto options = parse({"read", "a.pcap"});
    ASSERT_TRUE(options);
    EXPECT_FALSE(options->detail);
}

TEST(CommandLine, DetailFlagInAnyPosition) {
    for (const std::string flag : {"-d", "--detail"}) {
        const auto before = parse({flag, "read", "a.pcap"});
        ASSERT_TRUE(before) << flag;
        EXPECT_TRUE(before->detail) << flag;
        const auto after = parse({"capture", "1", flag});
        ASSERT_TRUE(after) << flag;
        EXPECT_TRUE(after->detail) << flag;
    }
}

TEST(CommandLine, ReadKeepsUtf8Path) {
    const auto options = parse({"--lang", "en", "read", "capturas\\año.pcap"});
    ASSERT_TRUE(options);
    EXPECT_EQ(options->command, Command::Read);
    EXPECT_EQ(options->file, "capturas\\año.pcap");
    EXPECT_EQ(options->language, Language::English);
}

TEST(CommandLine, HelpAndVersionWin) {
    auto options = parse({"read", "x.pcap", "--help"});
    ASSERT_TRUE(options);
    EXPECT_EQ(options->command, Command::Help);
    options = parse({"-V"});
    ASSERT_TRUE(options);
    EXPECT_EQ(options->command, Command::Version);
}

TEST(CommandLine, CaptureOnSeveralInterfaces) {
    const auto options = parse({"capture", "1", "Wi-Fi", "-c", "5", "3"});
    ASSERT_TRUE(options);
    EXPECT_EQ(options->interfaces, (std::vector<std::string>{"1", "Wi-Fi", "3"}));
    EXPECT_EQ(options->count, 5u);
}

TEST(CommandLine, FilterForCaptureAndRead) {
    const auto capture = parse({"capture", "1", "-f", "tcp port 443"});
    ASSERT_TRUE(capture);
    EXPECT_EQ(capture->filter, "tcp port 443");

    const auto read = parse({"--filter=udp and not port 53", "read", "a.pcap"});
    ASSERT_TRUE(read);
    EXPECT_EQ(read->file, "a.pcap");
    EXPECT_EQ(read->filter, "udp and not port 53");

    const auto none = parse({"read", "a.pcap"});
    ASSERT_TRUE(none);
    EXPECT_FALSE(none->filter);
}

TEST(CommandLine, EmptyFilterIsKept) {
    // An empty BPF expression is valid and accepts everything.
    const auto options = parse({"read", "a.pcap", "--filter="});
    ASSERT_TRUE(options);
    EXPECT_EQ(options->filter, "");
}

TEST(CommandLine, Errors) {
    expect_problem({"sniff"}, ArgumentError::UnknownCommand);
    expect_problem({"list", "--verbose"}, ArgumentError::UnknownOption);
    expect_problem({"list", "--lang"}, ArgumentError::MissingValue);
    expect_problem({"list", "--lang", "fr"}, ArgumentError::InvalidLanguage);
    expect_problem({"capture", "1", "-c"}, ArgumentError::MissingValue);
    expect_problem({"capture", "1", "-c", "0"}, ArgumentError::InvalidCount);
    expect_problem({"capture", "1", "-c", "-5"}, ArgumentError::InvalidCount);
    expect_problem({"capture", "1", "-c", "12abc"}, ArgumentError::InvalidCount);
    expect_problem({"capture", "1", "-c", "99999999999999999999999"}, ArgumentError::InvalidCount);
    expect_problem({"capture"}, ArgumentError::MissingInterface);
    expect_problem({"capture", "-f", "tcp"}, ArgumentError::MissingInterface);
    expect_problem({"capture", "1", "-f"}, ArgumentError::MissingValue);
    expect_problem({"read", "a.pcap", "--filter"}, ArgumentError::MissingValue);
    expect_problem({"read"}, ArgumentError::MissingFile);
    expect_problem({"read", "a.pcap", "b.pcap"}, ArgumentError::UnexpectedArgument);
    expect_problem({"list", "extra"}, ArgumentError::UnexpectedArgument);
}

TEST(CommandLine, ErrorRemembersRequestedLanguage) {
    const auto result = parse({"--lang", "es", "sniff"});
    ASSERT_FALSE(result);
    EXPECT_EQ(result.error().language, Language::Spanish);
    EXPECT_EQ(result.error().argument, "sniff");
}

TEST(Messages, EveryMessageIsTranslated) {
    for (int i = 0; i < static_cast<int>(Message::Count_); ++i) {
        const auto id = static_cast<Message>(i);
        EXPECT_FALSE(message(id, Language::English).empty()) << "message " << i;
        EXPECT_FALSE(message(id, Language::Spanish).empty()) << "message " << i;
    }
}

TEST(Messages, FormatsArguments) {
    EXPECT_EQ(format_message(Message::Summary, Language::Spanish, 3, 1),
              "Paquetes: 3, mal formados: 1");
    EXPECT_EQ(format_message(Message::UnknownCommand, Language::English, "sniff"),
              "unknown command: sniff");
}
