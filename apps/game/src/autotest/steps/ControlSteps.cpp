#include "autotest/steps/Steps.hpp"
#include "device_names.hpp"

namespace dwe::app {
namespace {

using ControlStepKind = AutotestStep::Kind;

void pressKey(const StepContext& context) {
  const platform::KeyCode code = keyNamed(context.step.text).value_or(platform::KeyCode{0});
  if (context.step.kind == ControlStepKind::Tap) {
    context.controls.key(code, true);
    context.controls.key(code, false, TapTicks);
  } else {
    context.controls.key(code, context.step.kind != ControlStepKind::Release);
  }
}

void pressButton(const StepContext& context) {
  const platform::GamepadButton pressed =
      gamepadButtonNamed(context.step.text).value_or(platform::GamepadButton::South);
  if (context.step.kind == ControlStepKind::Tap) {
    context.controls.button(pressed, true);
    context.controls.button(pressed, false, TapTicks);
  } else {
    context.controls.button(pressed, context.step.kind != ControlStepKind::Release);
  }
}

} // namespace

bool runControl(const StepContext& context) {
  StepProgress& progress = context.progress;
  if (progress.phase == 1) {
    return true;
  }
  if (context.step.kind != ControlStepKind::Axis && context.step.name == "key") {
    progress.phase = 1;
    pressKey(context);
    return false;
  }
  if (!context.ensureGamepad()) {
    return false;
  }
  progress.phase = 1;
  if (context.step.kind == ControlStepKind::Axis) {
    const auto named = gamepadAxisNamed(context.step.text);
    context.controls.axis(named.value_or(platform::GamepadAxis::LeftX), context.step.value);
  } else {
    pressButton(context);
  }
  return false;
}

bool runHold(const StepContext& context) {
  return context.holds.play(context.route.steps, context.index, context.ticks);
}

} // namespace dwe::app
