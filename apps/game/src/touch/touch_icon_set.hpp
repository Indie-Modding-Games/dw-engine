#pragma once

#include <dwe/render/renderer.hpp>

#include <array>
#include <utility>

#include "touch_icon.hpp"

namespace dwe::app::touch {

using TouchIconSet = std::array<render::TextureId, std::to_underlying(TouchIcon::Partner) + 1>;

} // namespace dwe::app::touch
