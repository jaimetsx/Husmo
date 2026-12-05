#pragma once

#include "husmo/decoder.hpp"

#include <QColor>

namespace husmo::gui {

// Families of packets that get their own row color in the packet table.
enum class ProtocolKind { Tcp, Udp, Icmp, Ipv4, Arp, Other, Malformed };

[[nodiscard]] ProtocolKind classify(const DecodedPacket& packet) noexcept;

// Light and dark palettes differ only in these tints; text keeps the
// palette's own color, so it reads well on both.
enum class ColorScheme { Light, Dark };

// Background tint for a row of `kind`; invalid (no tint) for Other.
[[nodiscard]] QColor rowBackground(ProtocolKind kind, ColorScheme scheme) noexcept;

// Text color to force on a tinted row, or invalid to keep the palette's.
[[nodiscard]] QColor rowForeground(ProtocolKind kind, ColorScheme scheme) noexcept;

// Strong color identifying `kind` in small marks such as the status bar dot.
[[nodiscard]] QColor accentColor(ProtocolKind kind) noexcept;

}  // namespace husmo::gui
