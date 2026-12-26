#include "flow/options/NamingCursor.hpp"

#include <array>
#include <format>
#include <utility>

namespace dwe::app {
namespace {

struct CursorDirection {
  std::string_view movement;
  std::string_view cross;
};

constexpr std::array Directions{
    CursorDirection{.movement = "move_up", .cross = "cross_up"},
    CursorDirection{.movement = "move_down", .cross = "cross_down"},
    CursorDirection{.movement = "move_left", .cross = "cross_left"},
    CursorDirection{.movement = "move_right", .cross = "cross_right"},
};
// From a button the cursor goes into the grid on this row: right to the left side's first column,
// left to the right side's last (NAMING_ROLLOVER: 0x19, 0x19 + 0x31).
constexpr std::size_t ButtonEntryRow = 5;
constexpr double NoCell = -1.0;

} // namespace

void NamingCursor::reset() {
  spot_ = {};
  held_.clear();
}

// Up and down wrap round each side's rows (namingSelectionDown: the last row to the first) and
// swap the buttons; right from a side's last column goes to the other side, or from the right side
// to Back; left from the left side's first column goes to Back, from the right side's to the left
// side; from a button right enters the left side and left the right side.
void NamingCursor::move(std::string_view action, std::size_t rows, std::size_t columns) {
  const std::size_t last = columns - 1;
  NamingSpot& at = spot_;
  if (at.button) {
    if (action == "move_up" || action == "move_down") {
      at.button = *at.button == NamingButton::Back ? NamingButton::Ok : NamingButton::Back;
    } else {
      at = {.button = std::nullopt,
            .side = action == "move_right" ? 0U : 1U,
            .row = ButtonEntryRow,
            .column = action == "move_right" ? 0 : last};
    }
    return;
  }
  if (action == "move_up") {
    at.row = at.row == 0 ? rows - 1 : at.row - 1;
  } else if (action == "move_down") {
    at.row = at.row + 1 == rows ? 0 : at.row + 1;
  } else if (action == "move_right") {
    if (at.column < last) {
      ++at.column;
    } else if (at.side == 0) {
      at.side = 1;
      at.column = 0;
    } else {
      at.button = NamingButton::Back;
    }
  } else if (at.column > 0) {
    --at.column;
  } else if (at.side == 1) {
    at.side = 0;
    at.column = last;
  } else {
    at.button = NamingButton::Back;
  }
}

std::optional<std::string> NamingCursor::repeat(const input::InputState& input, std::uint64_t delay,
                                                std::uint64_t period) {
  bool down = false;
  for (const auto& [movement, cross] : Directions) {
    if (input.wasPressed(movement) || input.wasPressed(cross)) {
      held_ = movement;
      heldTicks_ = 0;
      return held_;
    }
    down = down || (held_ == movement && (input.isDown(movement) || input.isDown(cross)));
  }
  if (!down) {
    held_.clear();
    return std::nullopt;
  }
  ++heldTicks_;
  if (heldTicks_ >= delay && (heldTicks_ - delay) % period == 0) {
    return held_;
  }
  return std::nullopt;
}

void NamingCursor::addSettings(screens::ScreenSettings& settings, std::size_t columns) const {
  const std::optional<NamingButton>& button = spot_.button;
  settings.push_back({.name = std::format("{}.cursor_row", NamingSettingPrefix),
                      .value = button ? NoCell : static_cast<double>(spot_.row)});
  settings.push_back(
      {.name = std::format("{}.cursor_column", NamingSettingPrefix),
       .value = button ? NoCell : static_cast<double>((spot_.side * columns) + spot_.column)});
  settings.push_back({.name = std::format("{}.cursor_button", NamingSettingPrefix),
                      .value = button ? static_cast<double>(std::to_underlying(*button)) : NoCell});
}

} // namespace dwe::app
