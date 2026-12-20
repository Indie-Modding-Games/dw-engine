#pragma once

// The checks and inputs the screen tests share: where a box lies, what overflows, a walkable
// minimap and a click of the mouse.

#include <PlatformEvents.hpp>
#include <Ui.hpp>
#include <UiMinimap.hpp>

#include <doctest/doctest.h>

#include <cstddef>

#include "game_pack_fixture.hpp"

namespace dwe::ui::fixture {

inline void checkInside(const Ui::Rect& inner, const Ui::Rect& outer) {
  constexpr float Tolerance = 0.5F;
  CHECK(inner.left >= outer.left - Tolerance);
  CHECK(inner.top >= outer.top - Tolerance);
  CHECK(inner.right <= outer.right + Tolerance);
  CHECK(inner.bottom <= outer.bottom + Tolerance);
}

inline Ui::Rect windowOf(int width, int height) {
  return {.left = 0.0F,
          .top = 0.0F,
          .right = static_cast<float>(width),
          .bottom = static_cast<float>(height)};
}

// Says which texts overflow their boxes, for the checks that follow.
inline void reportOverflows(const UiInspection& ui) {
  for (const UiInspection::TextOverflow& overflow : ui.overflowingTexts()) {
    MESSAGE(overflow.element << " '" << overflow.text << "' " << overflow.box << " by "
                             << overflow.overflow << " dp");
  }
}

inline void checkNoOverflow(const UiInspection& ui) {
  reportOverflows(ui);
  CHECK(ui.overflowingTexts().empty());
}

// A map of walkable cells, 100 units each.
inline MinimapGrid walkableGrid(int columns, int rows) {
  MinimapGrid grid{.columns = columns,
                   .rows = rows,
                   .cells = {},
                   .cellSize = 100.0F,
                   .originX = 0.0F,
                   .originZ = 0.0F};
  grid.cells.assign(static_cast<std::size_t>(columns) * static_cast<std::size_t>(rows),
                    MinimapCell::Walkable);
  return grid;
}

// The left button pressed and let go where the pointer is, as the platform reports it.
inline void leftClick(Screen& screen) {
  screen.ui->handleEvent(
      platform::MouseButtonChanged{.button = platform::MouseButton::Left, .down = true});
  screen.ui->handleEvent(
      platform::MouseButtonChanged{.button = platform::MouseButton::Left, .down = false});
  screen.frames(2);
}

// The pointer moved to a point and clicked there.
inline void clickAt(Screen& screen, Ui::Point at) {
  screen.ui->handleEvent(platform::MouseMoved{.x = at.x, .y = at.y});
  leftClick(screen);
}

} // namespace dwe::ui::fixture
