#pragma once

#include <QIcon>

namespace husmo::gui {

enum class IconName { Start, Stop, Clear, Refresh, Interfaces, Filter, Layer, App };

// husmo's own icons, drawn from the SVG files embedded under :/icons. They
// are rendered with QSvgRenderer, so they stay sharp at any size and need no
// image format plugin.
[[nodiscard]] QIcon icon(IconName name);

}  // namespace husmo::gui
