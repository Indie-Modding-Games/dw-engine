#pragma once

#include <cstddef>
#include <cstdint>
#include <variant>

namespace dwe::ui {

enum class PointerButton : std::uint8_t { Left, Middle, Right, Back, Forward };

inline constexpr std::size_t PointerButtonCount = 5;

// The pointer moved to a position in window pixels.
struct PointerMoved {
  float x;
  float y;
};

struct PointerButtonChanged {
  PointerButton button;
  bool down;
};

// The wheel turned: positive y is away from the player (scrolling up), positive x is to the right.
struct WheelMoved {
  float x;
  float y;
};

// The window lost the focus.
struct InputFocusLost {};

struct ViewResized {
  int width;
  int height;
};

// A window event the UI may take.
using UiEvent =
    std::variant<PointerMoved, PointerButtonChanged, WheelMoved, InputFocusLost, ViewResized>;

} // namespace dwe::ui
