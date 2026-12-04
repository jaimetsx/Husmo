#pragma once

namespace husmo::gui {

// True when the process runs with administrator rights (elevated token).
[[nodiscard]] bool is_elevated() noexcept;

}  // namespace husmo::gui
