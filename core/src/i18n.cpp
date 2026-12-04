#include "husmo/i18n.hpp"

#include <algorithm>

namespace husmo {

namespace {

using T = Translation<Text>;

constexpr std::array translations{
    T{Text::Bytes, "bytes", "bytes"},
    T{Text::Malformed, "malformed {}: {}", "{} mal formado: {}"},
    T{Text::Truncated, "truncated", "truncado"},
    T{Text::NotDecoded, "not decoded", "no decodificado"},
    T{Text::Fragment, "fragment, offset {}", "fragmento, desplazamiento {}"},
    T{Text::IpProtocol, "IP protocol {}", "protocolo IP {}"},
    T{Text::ErrorTruncated, "truncated", "truncado"},
    T{Text::ErrorInvalidVersion, "invalid version", "versión no válida"},
    T{Text::ErrorInvalidHeaderLength, "invalid header length", "longitud de cabecera no válida"},
    T{Text::ErrorInvalidTotalLength, "invalid length", "longitud no válida"},
    T{Text::IcmpEchoReply, "echo reply", "respuesta de eco"},
    T{Text::IcmpDestinationUnreachable, "destination unreachable", "destino inalcanzable"},
    T{Text::IcmpRedirect, "redirect", "redirección"},
    T{Text::IcmpEchoRequest, "echo request", "solicitud de eco"},
    T{Text::IcmpTimeExceeded, "time exceeded", "tiempo excedido"},
    T{Text::IcmpParameterProblem, "parameter problem", "problema de parámetros"},
    T{Text::IcmpOther, "type {} code {}", "tipo {} código {}"},
};
static_assert(covers_every_id_in_order(translations),
              "translations must list every Text, in enum order, in both languages");

[[nodiscard]] constexpr char to_lower_ascii(char c) noexcept {
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
}

// `lower` must already be lowercase.
[[nodiscard]] constexpr bool equals_ignoring_case(std::string_view input,
                                                  std::string_view lower) noexcept {
    return std::ranges::equal(input, lower,
                              [](char a, char b) { return to_lower_ascii(a) == b; });
}

}  // namespace

std::optional<Language> parse_language(std::string_view name) noexcept {
    for (const std::string_view candidate : {"en", "english"}) {
        if (equals_ignoring_case(name, candidate)) {
            return Language::English;
        }
    }
    for (const std::string_view candidate : {"es", "spanish", "español"}) {
        if (equals_ignoring_case(name, candidate)) {
            return Language::Spanish;
        }
    }
    return std::nullopt;
}

std::string_view language_code(Language language) noexcept {
    return language == Language::Spanish ? "es" : "en";
}

std::string_view text(Text id, Language language) noexcept {
    return lookup(translations, id, language);
}

}  // namespace husmo
