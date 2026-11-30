#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>

#include "touch_icon.hpp"

namespace dwe::app::touch {

// A rectangle of an icon sheet, in the sheet's own pixels (before any upscale).
struct SheetRect {
  std::uint32_t x = 0;
  std::uint32_t y = 0;
  std::uint32_t width = 0;
  std::uint32_t height = 0;
};

// One touch icon cut out of a sheet, read with a palette for an indexed sheet.
struct TouchIconCut {
  TouchIcon icon = TouchIcon::Praise;
  std::optional<std::size_t> palette;
  SheetRect rect;
};

} // namespace dwe::app::touch
