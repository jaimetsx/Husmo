#pragma once

#include "protocol_style.hpp"

class QApplication;

namespace husmo::gui {

// Fusion style with husmo's style sheet. Colors come from the palette, which
// Qt keeps in step with the Windows light or dark mode.
void applyTheme(QApplication& app);

// Rebuilds the style sheet from the current palette, after a switch between
// light and dark mode.
void refreshStyleSheet();

// Whether the application palette is currently light or dark.
[[nodiscard]] ColorScheme currentColorScheme();

// Colors shared by widgets that paint status by hand.
inline constexpr unsigned ok_color = 0x2e9e57;     // valid filter, capturing
inline constexpr unsigned error_color = 0xd63c3c;  // invalid filter, failures
inline constexpr unsigned busy_color = 0xd9a41b;   // starting, stopping

}  // namespace husmo::gui
