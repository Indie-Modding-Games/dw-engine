#pragma once

#include <dwe/input/touch/controls/control.hpp>

#include "control_scene.hpp"

namespace dwe::input::touch {

[[nodiscard]] bool controlVisible(const Control& control, const ControlScene& scene);

} // namespace dwe::input::touch
