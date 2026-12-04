#pragma once

#include <dwe/input/input_state.hpp>
#include <dwe/screens/screen_settings.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "flow/options/NamingTypes.hpp"

namespace dwe::app {

// The naming box's cursor (namingSelectionUp, namingSelectionDown, namingSelectionLeft,
// namingSelectionRight) and the movement key held to repeat it.
class NamingCursor {
public:
  void reset();
  void place(const NamingSpot& spot) { spot_ = spot; }
  void goTo(NamingButton button) { spot_.button = button; }
  [[nodiscard]] const NamingSpot& spot() const { return spot_; }
  // One step of a movement key over a grid of `rows` rows of two sides `columns` wide.
  void move(std::string_view action, std::size_t rows, std::size_t columns);
  // The movement key pressed in this tick, or the one held once it repeats (script_common.c: a
  // held key moves again after `delay` ticks, then every `period`).
  [[nodiscard]] std::optional<std::string> repeat(const input::InputState& input,
                                                  std::uint64_t delay, std::uint64_t period);
  void release() { held_.clear(); }
  // naming_box.cursor_row, .cursor_column and .cursor_button.
  void addSettings(screens::ScreenSettings& settings, std::size_t columns) const;

private:
  NamingSpot spot_;
  // The movement key held and for how many ticks (setInputRepeatMask(0xF000)).
  std::string held_;
  std::uint64_t heldTicks_ = 0;
};

} // namespace dwe::app
