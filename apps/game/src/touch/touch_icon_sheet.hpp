#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "touch_icon_cut.hpp"

namespace dwe::app::touch {

// The field menu icons a UI skin draws, which the touch buttons take for that skin.
struct TouchIconSheet {
  std::string_view skin;
  std::string_view asset;
  std::uint32_t width = 0;
  std::span<const TouchIconCut> cuts;
  bool warnsWhenMissing = false;
};

} // namespace dwe::app::touch
