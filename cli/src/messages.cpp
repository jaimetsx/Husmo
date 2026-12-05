#include "messages.hpp"

#include <array>

namespace husmo::cli {

namespace {

using Translation = husmo::Translation<Message>;

constexpr std::array translations{
    Translation{Message::Usage,
                R"(husmo-cli {} - a simple packet analyzer

Usage:
  husmo-cli list                                  List the network interfaces
  husmo-cli capture <interface>... [options]      Capture live traffic (Ctrl+C stops)
  husmo-cli read <file.pcap> [options]            Show the packets of a capture file

<interface> is the number shown by 'list', the device name or the Windows
name. Give several to capture on all of them at once.

Options:
  -f, --filter F  Keep only packets that match the BPF filter F,
                  e.g. "tcp port 443" or "host 192.168.1.1 and not arp"
  -c, --count N   Stop after N packets
  -d, --detail    Show every layer and a hex dump of each packet
  --lang en|es    Language of the output (default: the system language)
  -h, --help      Show this help
  -V, --version   Show the version
)",
                R"(husmo-cli {} - un analizador de paquetes sencillo

Uso:
  husmo-cli list                                  Lista las interfaces de red
  husmo-cli capture <interfaz>... [opciones]      Captura tráfico en vivo (Ctrl+C para)
  husmo-cli read <fichero.pcap> [opciones]        Muestra los paquetes de un fichero

<interfaz> es el número que muestra 'list', el nombre del dispositivo o el
nombre de Windows. Indica varias para capturar en todas a la vez.

Opciones:
  -f, --filter F  Deja solo los paquetes que cumplen el filtro BPF F,
                  p. ej. "tcp port 443" o "host 192.168.1.1 and not arp"
  -c, --count N   Para tras N paquetes
  -d, --detail    Muestra cada capa y un volcado hexadecimal de cada paquete
  --lang en|es    Idioma de la salida (por defecto: el del sistema)
  -h, --help      Muestra esta ayuda
  -V, --version   Muestra la versión
)"},
    Translation{Message::VersionLine, "husmo-cli {}", "husmo-cli {}"},
    Translation{Message::SeeHelp, "Run 'husmo-cli --help' for usage.",
                "Ejecuta 'husmo-cli --help' para ver cómo se usa."},
    Translation{Message::UnknownCommand, "unknown command: {}", "comando desconocido: {}"},
    Translation{Message::UnknownOption, "unknown option: {}", "opción desconocida: {}"},
    Translation{Message::MissingValue, "option {} needs a value",
                "la opción {} necesita un valor"},
    Translation{Message::InvalidLanguage, "unsupported language: {} (use en or es)",
                "idioma no soportado: {} (usa en o es)"},
    Translation{Message::InvalidCount, "invalid packet count: {}",
                "número de paquetes no válido: {}"},
    Translation{Message::MissingInterface,
                "missing interface; run 'husmo-cli list' to see them",
                "falta la interfaz; ejecuta 'husmo-cli list' para verlas"},
    Translation{Message::MissingFile, "missing capture file", "falta el fichero de captura"},
    Translation{Message::UnexpectedArgument, "unexpected argument: {}",
                "argumento inesperado: {}"},
    Translation{Message::NpcapNotFound,
                "Npcap is not installed. Install it from https://npcap.com to capture traffic.",
                "Npcap no está instalado. Instálalo desde https://npcap.com para capturar tráfico."},
    Translation{Message::ListFailed, "cannot list the interfaces: {}",
                "no se pueden listar las interfaces: {}"},
    Translation{Message::NoInterfaces, "No network interfaces found.",
                "No se ha encontrado ninguna interfaz de red."},
    Translation{Message::Loopback, "loopback", "loopback"},
    Translation{Message::NoAddress, "no IPv4 address", "sin dirección IPv4"},
    Translation{Message::InterfaceNotFound,
                "no interface matches '{}'; run 'husmo-cli list' to see them",
                "ninguna interfaz coincide con '{}'; ejecuta 'husmo-cli list' para verlas"},
    Translation{Message::OpenFailed, "cannot capture on {}: {}", "no se puede capturar en {}: {}"},
    Translation{Message::NotEthernet, "{} is not an Ethernet interface; it is not supported yet",
                "{} no es una interfaz Ethernet; todavía no está soportada"},
    Translation{Message::CaptureFailed, "capture error: {}", "error de captura: {}"},
    Translation{Message::InvalidFilter, "invalid filter: {}", "filtro no válido: {}"},
    Translation{Message::InterfaceStopped, "capture on {} stopped: {}",
                "la captura en {} se ha detenido: {}"},
    Translation{Message::CapturingOn, "Capturing on {}. Press Ctrl+C to stop.",
                "Capturando en {}. Pulsa Ctrl+C para parar."},
    // "label: number" reads correctly for any count, unlike "1 packets".
    Translation{Message::Summary, "Packets: {}, malformed: {}", "Paquetes: {}, mal formados: {}"},
    Translation{Message::FileCannotOpen, "cannot open {}", "no se puede abrir {}"},
    Translation{Message::FileReadFailed, "{}: read error", "{}: error de lectura"},
    Translation{Message::FileNotPcap, "{} is not a pcap file (pcapng is not supported yet)",
                "{} no es un fichero pcap (pcapng todavía no está soportado)"},
    Translation{Message::FileTruncatedHeader, "{}: the file header is incomplete",
                "{}: la cabecera del fichero está incompleta"},
    Translation{Message::FileBadVersion, "{}: unsupported pcap version",
                "{}: versión de pcap no soportada"},
    Translation{Message::FileNotEthernet, "{}: only Ethernet captures are supported",
                "{}: solo se soportan capturas Ethernet"},
    Translation{Message::FileTruncatedPacket, "{}: the file ends in the middle of packet {}",
                "{}: el fichero termina a mitad del paquete {}"},
    Translation{Message::FilePacketTooLarge, "{}: packet {} declares an impossible size",
                "{}: el paquete {} declara un tamaño imposible"},
};

static_assert(covers_every_id_in_order(translations),
              "translations must list every Message, in enum order, in both languages");

}  // namespace

std::string_view message(Message id, Language language) noexcept {
    return lookup(translations, id, language);
}

}  // namespace husmo::cli
