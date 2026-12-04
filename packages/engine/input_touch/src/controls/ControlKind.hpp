#pragma once

#include <cstdint>

namespace dwe::input::touch {

enum class ControlKind : std::uint8_t {
  Hub,
  Back,
  Bubble,
  FightBag,
  SelectPill,
  StartPill,
  MenuAction,
  FanItem,
};

} // namespace dwe::input::touch
