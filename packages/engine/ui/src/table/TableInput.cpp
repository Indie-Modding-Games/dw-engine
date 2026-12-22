#include "table/TableInput.hpp"

#include <UiHostInput.hpp>

#include <algorithm>
#include <cmath>
#include <utility>
#include <variant>

namespace dwe::ui {
namespace {

std::int32_t whole(float value) {
  return static_cast<std::int32_t>(value);
}

// The whole steps of a wheel, the rest kept for its next event.
std::int32_t takeWhole(float& steps) {
  const float taken = std::trunc(steps);
  steps -= taken;
  return whole(taken);
}

static_assert(DWE_UI_NAV_UP == std::to_underlying(NavCommand::Up) &&
              DWE_UI_NAV_BATTLE_TARGET == std::to_underlying(NavCommand::BattleTarget));

} // namespace

PointerPart pointerPartOf(const UiEvent& event) {
  if (const auto* moved = std::get_if<PointerMoved>(&event)) {
    return {.type = DWE_UI_EV_POINTER_MOVE, .x = moved->x, .y = moved->y};
  }
  if (const auto* wheel = std::get_if<WheelMoved>(&event)) {
    return {.type = DWE_UI_EV_WHEEL, .x = wheel->x, .y = wheel->y};
  }
  if (const auto* button = std::get_if<PointerButtonChanged>(&event)) {
    return {.type = button->down ? std::uint32_t{DWE_UI_EV_POINTER_DOWN}
                                 : std::uint32_t{DWE_UI_EV_POINTER_UP},
            .button = static_cast<std::uint32_t>(button->button)};
  }
  return {.type = DWE_UI_EV_FOCUS_LOST};
}

dwe_ui_event TableInput::eventOf(const UiEvent& event) {
  const PointerPart part = pointerPartOf(event);
  dwe_ui_event made{.size = sizeof(dwe_ui_event),
                    .type = part.type,
                    .x = 0,
                    .y = 0,
                    .dx = 0,
                    .dy = 0,
                    .button = part.button,
                    .finger = 0,
                    .text = nullptr,
                    .text_len = 0};
  if (part.type == DWE_UI_EV_POINTER_MOVE) {
    pointer_ = {.x = part.x, .y = part.y};
  } else if (part.type == DWE_UI_EV_WHEEL) {
    wheel_.x += part.x;
    wheel_.y += part.y;
    made.dx = takeWhole(wheel_.x);
    made.dy = takeWhole(wheel_.y);
  }
  made.x = whole(pointer_.x);
  made.y = whole(pointer_.y);
  return made;
}

// Without a game menu to open (the title, a movie), Start does what `menu` does, as in the
// documents (MenuNavigation).
std::vector<std::uint8_t> TableInput::stepsOf(const dwe_ui_host& host, double seconds) {
  if (host.input == nullptr) {
    return {};
  }
  const HostInput input{host};
  std::vector<NavCommand> commands;
  navigation_.tick(input, seconds, commands);
  if (!menuOpens_ && input.wasPressed("pause") && !input.wasPressed("menu")) {
    commands.push_back(NavCommand::Menu);
  }
  std::vector<std::uint8_t> steps(commands.size());
  std::ranges::transform(commands, steps.begin(),
                         [](NavCommand command) { return std::to_underlying(command); });
  return steps;
}

} // namespace dwe::ui
