#pragma once

#include <dwe/input/touch/controls/touch_action.hpp>

#include "touch_action_scene.hpp"

namespace dwe::app::touch {

// What a confirm would do now, shown on the big touch button (apps/docs/architecture/controls.md).
[[nodiscard]] input::touch::TouchAction touchActionFor(const TouchActionScene& scene);

} // namespace dwe::app::touch
