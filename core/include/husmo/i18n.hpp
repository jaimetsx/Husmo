#pragma once

#include <array>
#include <cstddef>
#include <format>
#include <optional>
#include <string>
#include <string_view>

namespace husmo {

enum class Language { English, Spanish };

// One entry of a translation table. `Id` is an enum whose last value is Count_.
template <typename Id>
struct Translation {
    Id id;
    std::string_view english;
    std::string_view spanish;
};

// True when the table lists every Id exactly once, in enum order, so that it
// can be indexed by the enum value. Meant for static_assert.
template <typename Id, std::size_t N>
[[nodiscard]] constexpr bool covers_every_id_in_order(
    const std::array<Translation<Id>, N>& table) noexcept {
    if (N != static_cast<std::size_t>(Id::Count_)) {
        return false;
    }
    for (std::size_t i = 0; i < N; ++i) {
        if (static_cast<std::size_t>(table[i].id) != i || table[i].english.empty() ||
            table[i].spanish.empty()) {
            return false;
        }
    }
    return true;
}

template <typename Id, std::size_t N>
[[nodiscard]] constexpr std::string_view lookup(const std::array<Translation<Id>, N>& table, Id id,
                                                Language language) noexcept {
    const auto index = static_cast<std::size_t>(id);
    if (index >= N) {
        return {};
    }
    return language == Language::Spanish ? table[index].spanish : table[index].english;
}

// Accepts "en"/"english" and "es"/"spanish"/"español" (ASCII letters are
// matched case-insensitively).
[[nodiscard]] std::optional<Language> parse_language(std::string_view name) noexcept;
[[nodiscard]] std::string_view language_code(Language language) noexcept;

// Texts produced by the core when presenting packets. Entries containing {}
// are std::format strings: each language may order the arguments differently.
enum class Text {
    Bytes,                   // unit after a packet size
    Malformed,               // {} = layer name, {} = reason
    Truncated,               // packet shorter than its headers declare
    NotDecoded,              // protocol husmo does not parse yet
    Fragment,                // {} = offset in bytes
    IpProtocol,              // {} = protocol number
    ErrorTruncated,
    ErrorInvalidVersion,
    ErrorInvalidHeaderLength,
    ErrorInvalidTotalLength,
    IcmpEchoReply,
    IcmpDestinationUnreachable,
    IcmpRedirect,
    IcmpEchoRequest,
    IcmpTimeExceeded,
    IcmpParameterProblem,
    IcmpOther,               // {} = type, {} = code
    // Per-layer detail (see detail.hpp). Layers take source and destination.
    LayerEthernet,
    LayerIpv4,
    LayerTcp,
    LayerUdp,
    LayerIcmp,
    FieldDestination,
    FieldSource,
    FieldEtherType,
    FieldVlanId,
    FieldVersion,
    FieldHeaderLength,
    FieldDscpEcn,
    FieldTotalLength,
    FieldTotalLengthFromCapture,
    FieldIdentification,     // {} = hex value, {} = decimal value
    FieldIpFlags,
    FieldFragmentOffset,
    FieldTtl,
    FieldProtocol,
    FieldChecksum,
    FieldOptions,
    FieldSourcePort,
    FieldDestinationPort,
    FieldSequenceNumber,
    FieldAcknowledgmentNumber,
    FieldTcpFlags,           // {} = value, {} = flag names
    FieldWindow,
    FieldUrgentPointer,
    FieldUdpLength,
    FieldIcmpType,           // {} = type, {} = description
    FieldIcmpCode,
    FieldIdentifier,
    FieldData,
    FieldPadding,
    FlagsNone,
    Count_,                  // number of entries; keep last
};

[[nodiscard]] std::string_view text(Text id, Language language) noexcept;

// text() with its {} placeholders filled in.
template <typename... Args>
[[nodiscard]] std::string translate(Text id, Language language, const Args&... args) {
    return std::vformat(text(id, language), std::make_format_args(args...));
}

}  // namespace husmo
