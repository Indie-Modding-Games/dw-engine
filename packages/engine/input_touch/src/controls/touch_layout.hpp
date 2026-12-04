#pragma once

#include <CoreMath.hpp>

#include <vector>

#include "controls/ControlShape.hpp"
#include "layout_frame.hpp"

namespace dwe::input::touch {

[[nodiscard]] float layoutUnit(float width, float height, float scale);
[[nodiscard]] std::vector<ControlShape> layoutShapes(const LayoutFrame& frame);
[[nodiscard]] glm::vec2 stickRest(const LayoutFrame& frame);

} // namespace dwe::input::touch
