#include "controls/ControlsController.hpp"

#include <ControlName.hpp>
#include <RebindableActions.hpp>

#include <format>
#include <utility>
#include <variant>
#include <vector>

#include "core/settings/UserConfig.hpp"

namespace dwe::app {
namespace {

using input::ControlSide;

constexpr std::string_view KeyboardColumn = "keyboard";
constexpr std::string_view GamepadColumn = "gamepad";

std::string_view columnOf(ControlSide side) {
  return side == ControlSide::Gamepad ? GamepadColumn : KeyboardColumn;
}

std::string joined(const std::vector<std::string>& words) {
  std::string text;
  for (const std::string& word : words) {
    text.append(text.empty() ? "" : " ").append(word);
  }
  return text;
}

std::string controlsOf(const input::ActionMap& map, std::string_view action, ControlSide side) {
  std::vector<std::string> names;
  for (const input::Binding& control : input::bindingsOf(map, action, side)) {
    names.push_back(input::controlName(control));
  }
  return joined(names);
}

std::optional<std::string> kept(std::string changes) {
  return changes.empty() ? std::nullopt : std::optional{std::move(changes)};
}

void publishControls(ui::Ui& ui, const input::ControlRebinding& controls) {
  std::vector<std::string> rows;
  for (const input::ActionUse& use : input::actionUses()) {
    if (use.group.empty()) {
      continue;
    }
    rows.push_back(std::format("{}/{}", use.group, use.action));
    for (const ControlSide side : {ControlSide::KeyboardMouse, ControlSide::Gamepad}) {
      ui.setSetting(std::format("controls.{}.{}", columnOf(side), use.action),
                    controlsOf(controls.map(), use.action, side));
    }
    ui.setSetting(std::format("controls.changed.{}", use.action), controls.changed(use.action));
  }
  ui.setSetting("controls.any_changed", controls.anyChanged());
  ui.setSetting("controls.actions", joined(rows));
}

void publishCapture(ui::Ui& ui, const ControlCapture& capture, bool taken) {
  const bool waiting = capture.waiting();
  if (!taken) {
    ui.setSetting("controls.taken", std::string{});
    ui.setSetting("controls.taken_by", std::string{});
    ui.setSetting("controls.can_swap", false);
  }
  ui.setSetting("controls.capture_side",
                std::string{waiting ? columnOf(capture.side()) : std::string_view{}});
  ui.setSetting("controls.capture_seconds",
                static_cast<double>(waiting ? capture.secondsLeft() : 0));
  ui.setSetting("controls.capture", waiting ? capture.action() : std::string{});
}

} // namespace

ControlsController::ControlsController(const Deps& deps) : deps_{deps} {
  const AppSettings& app = deps_.config.settings.app;
  rebinding_.apply(ControlSide::KeyboardMouse, app.keyboardControls.value_or(std::string{}));
  rebinding_.apply(ControlSide::Gamepad, app.gamepadControls.value_or(std::string{}));
  deps_.input.controls().setPlayer(rebinding_.map());
}

void ControlsController::open() {
  capture_.stop();
  taken_.reset();
  publishControls(deps_.ui, rebinding_);
  publishCapture(deps_.ui, capture_, taken_.has_value());
  deps_.ui.show(ControlsDocument, true);
}

void ControlsController::done() {
  cancel();
  deps_.ui.hide(ControlsDocument);
}

void ControlsController::leave() {
  if (capture_.waiting() || taken_) {
    cancel();
  } else {
    done();
  }
}

void ControlsController::capture(const ui::UiValue& target) {
  const std::string* text = std::get_if<std::string>(&target);
  const std::size_t slash = text != nullptr ? text->find('/') : std::string::npos;
  if (slash == std::string::npos || !deps_.ui.isVisible(ControlsDocument)) {
    return;
  }
  const std::string action = text->substr(slash + 1);
  if (!input::isRebindable(action)) {
    return;
  }
  taken_.reset();
  capture_.start(
      action, text->starts_with(GamepadColumn) ? ControlSide::Gamepad : ControlSide::KeyboardMouse,
      deps_.input);
  publishCapture(deps_.ui, capture_, taken_.has_value());
}

void ControlsController::cancel() {
  capture_.stop();
  taken_.reset();
  publishCapture(deps_.ui, capture_, taken_.has_value());
}

void ControlsController::swap() {
  if (const auto taken = std::exchange(taken_, std::nullopt)) {
    rebinding_.rebind(taken->action, taken->control, true);
    keep();
  }
}

void ControlsController::reset(const ui::UiValue& action) {
  if (const std::string* name = std::get_if<std::string>(&action)) {
    taken_.reset();
    rebinding_.reset(*name);
    keep();
  }
}

void ControlsController::resetAll() {
  taken_.reset();
  rebinding_.resetAll();
  keep();
}

void ControlsController::advance(double nowSeconds) {
  if (!capture_.waiting()) {
    return;
  }
  const int before = capture_.secondsLeft();
  if (!capture_.advance(nowSeconds) || !deps_.ui.isVisible(ControlsDocument)) {
    cancel();
  } else if (capture_.secondsLeft() != before) {
    publishCapture(deps_.ui, capture_, taken_.has_value());
  }
}

bool ControlsController::take(const platform::Event& event) {
  if (!capture_.waiting()) {
    return false;
  }
  const ControlCapture::Step step = capture_.take(event);
  if (step.cancelled) {
    cancel();
  } else if (step.control) {
    const std::string action = capture_.action();
    capture_.stop();
    answer(action, *step.control);
  }
  return step.taken;
}

void ControlsController::answer(const std::string& action, const input::Binding& control) {
  const input::RebindOutcome outcome = rebinding_.rebind(action, control);
  if (outcome.kind == input::RebindOutcome::Kind::Bound) {
    keep();
    return;
  }
  if (outcome.kind == input::RebindOutcome::Kind::Taken) {
    taken_ = Taken{.action = action, .control = control};
  }
  publishCapture(deps_.ui, capture_, taken_.has_value());
  deps_.ui.setSetting("controls.can_swap", outcome.swappable);
  deps_.ui.setSetting("controls.taken_by", outcome.kind == input::RebindOutcome::Kind::Taken
                                               ? joined(outcome.holders)
                                               : std::string{});
  deps_.ui.setSetting("controls.taken", input::controlName(control));
}

void ControlsController::keep() {
  AppSettings& app = deps_.config.settings.app;
  app.keyboardControls = kept(rebinding_.changes(ControlSide::KeyboardMouse));
  app.gamepadControls = kept(rebinding_.changes(ControlSide::Gamepad));
  deps_.config.save();
  deps_.input.controls().setPlayer(rebinding_.map());
  publishControls(deps_.ui, rebinding_);
  publishCapture(deps_.ui, capture_, taken_.has_value());
}

} // namespace dwe::app
