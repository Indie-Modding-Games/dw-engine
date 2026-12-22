#pragma once

#include <UiEvent.hpp>
#include <UiNavigation.hpp>

#include <dwe_ui_backend.h>

#include <cstdint>
#include <vector>

namespace dwe::ui {

// The pointer half of an event: a move's place or a wheel's steps in x and y. Any other event is
// DWE_UI_EV_FOCUS_LOST.
struct PointerPart {
  std::uint32_t type;
  float x = 0.0F;
  float y = 0.0F;
  std::uint32_t button = 0;
};

[[nodiscard]] PointerPart pointerPartOf(const UiEvent& event);

// The player's input as a backend without documents gets it: the menu steps already made, whole
// pixels and wheel steps, and the pointer's place in every event.
class TableInput {
public:
  [[nodiscard]] dwe_ui_event eventOf(const UiEvent& event);

  // The menu steps of a tick.
  [[nodiscard]] std::vector<std::uint8_t> stepsOf(const dwe_ui_host& host, double seconds);

  // Whether the menu step opens a screen of the game now.
  void setMenuOpens(bool opens) { menuOpens_ = opens; }

private:
  Navigation navigation_;
  PointerMoved pointer_{};
  WheelMoved wheel_{};
  bool menuOpens_ = false;
};

} // namespace dwe::ui
