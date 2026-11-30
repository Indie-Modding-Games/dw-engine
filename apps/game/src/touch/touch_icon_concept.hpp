#pragma once

#include <string_view>

#include "touch_icon.hpp"

namespace dwe::app::touch {

// A picture of the concept's own set (ui/touch), the one every skin starts from.
struct TouchIconConcept {
  TouchIcon icon = TouchIcon::Praise;
  std::string_view asset;
};

} // namespace dwe::app::touch
