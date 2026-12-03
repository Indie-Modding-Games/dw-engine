#pragma once

#include <dwe/platform/platform.hpp>
#include <dwe/ui/ui.hpp>

#include <functional>
#include <optional>
#include <string>

namespace dwe::app {

// The UI's cursor callback (ui::UiDesc::cursor): the current skin installs its own mouse cursor as
// the system pointer, so it stays on top of every screen, and a skin without one returns the arrow
// to the system. A cursor the platform refuses is logged after `logPrefix`.
[[nodiscard]] std::function<void(std::optional<ui::UiCursor>)>
skinCursor(platform::Platform& platform, std::string logPrefix);

} // namespace dwe::app
