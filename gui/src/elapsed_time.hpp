#pragma once

#include <QString>

#include <chrono>

namespace husmo::gui {

// "MM:SS" under an hour, "H:MM:SS" from then on; negative times show as 00:00.
[[nodiscard]] QString formatElapsed(std::chrono::seconds elapsed);

}  // namespace husmo::gui
