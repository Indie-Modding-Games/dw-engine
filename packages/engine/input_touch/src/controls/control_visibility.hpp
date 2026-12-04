#pragma once

#include "control_scene.hpp"
#include "controls/TouchControl.hpp"

namespace dwe::input::touch {

[[nodiscard]] bool controlVisible(const Control& control, const ControlScene& scene);

} // namespace dwe::input::touch
