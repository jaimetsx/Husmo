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
    T{Text::LayerEthernet, "Ethernet II, Src: {}, Dst: {}", "Ethernet II, origen: {}, destino: {}"},
    T{Text::LayerIpv4, "Internet Protocol Version 4, Src: {}, Dst: {}",
      "Protocolo de Internet versión 4, origen: {}, destino: {}"},
    T{Text::LayerTcp, "Transmission Control Protocol, Src Port: {}, Dst Port: {}",
      "Protocolo de control de transmisión, puerto de origen: {}, puerto de destino: {}"},
    T{Text::LayerUdp, "User Datagram Protocol, Src Port: {}, Dst Port: {}",
      "Protocolo de datagramas de usuario, puerto de origen: {}, puerto de destino: {}"},
    T{Text::LayerIcmp, "Internet Control Message Protocol",
      "Protocolo de mensajes de control de Internet"},
    T{Text::FieldDestination, "Destination: {}", "Destino: {}"},
    T{Text::FieldSource, "Source: {}", "Origen: {}"},
    T{Text::FieldEtherType, "Type: {}", "Tipo: {}"},
    T{Text::FieldVlanId, "VLAN ID: {}", "ID de VLAN: {}"},
    T{Text::FieldVersion, "Version: {}", "Versión: {}"},
    T{Text::FieldHeaderLength, "Header length: {} bytes", "Longitud de cabecera: {} bytes"},
    T{Text::FieldDscpEcn, "Differentiated services: 0x{:02x}", "Servicios diferenciados: 0x{:02x}"},
    T{Text::FieldTotalLength, "Total length: {}", "Longitud total: {}"},
    T{Text::FieldTotalLengthFromCapture, "Total length: 0 (the captured length is used)",
      "Longitud total: 0 (se usa la longitud capturada)"},
    T{Text::FieldIdentification, "Identification: 0x{:04x} ({})", "Identificación: 0x{:04x} ({})"},
    T{Text::FieldIpFlags, "Flags: {}", "Indicadores: {}"},
    T{Text::FieldFragmentOffset, "Fragment offset: {} bytes", "Desplazamiento de fragmento: {} bytes"},
    T{Text::FieldTtl, "Time to live: {}", "Tiempo de vida: {}"},
    T{Text::FieldProtocol, "Protocol: {}", "Protocolo: {}"},
    T{Text::FieldChecksum, "Checksum: 0x{:04x}", "Suma de comprobación: 0x{:04x}"},
    T{Text::FieldOptions, "Options: {} bytes", "Opciones: {} bytes"},
    T{Text::FieldSourcePort, "Source port: {}", "Puerto de origen: {}"},
    T{Text::FieldDestinationPort, "Destination port: {}", "Puerto de destino: {}"},
    T{Text::FieldSequenceNumber, "Sequence number: {}", "Número de secuencia: {}"},
    T{Text::FieldAcknowledgmentNumber, "Acknowledgment number: {}", "Número de acuse de recibo: {}"},
    T{Text::FieldTcpFlags, "Flags: 0x{:02x} ({})", "Indicadores: 0x{:02x} ({})"},
    T{Text::FieldWindow, "Window: {}", "Ventana: {}"},
    T{Text::FieldUrgentPointer, "Urgent pointer: {}", "Puntero urgente: {}"},
    T{Text::FieldUdpLength, "Length: {}", "Longitud: {}"},
    T{Text::FieldIcmpType, "Type: {} ({})", "Tipo: {} ({})"},
    T{Text::FieldIcmpCode, "Code: {}", "Código: {}"},
    T{Text::FieldIdentifier, "Identifier: {}", "Identificador: {}"},
    T{Text::FieldData, "Data: {} bytes", "Datos: {} bytes"},
    T{Text::FieldPadding, "Padding: {} bytes", "Relleno: {} bytes"},
    T{Text::FlagsNone, "none", "ninguno"},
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
