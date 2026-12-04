#include "autotest/StepContext.hpp"

#include <format>

namespace dwe::app {

AutotestDevice StepContext::pressDevice() const {
  return device() == AutotestDevice::Gamepad ? AutotestDevice::Gamepad : AutotestDevice::Keyboard;
}

void StepContext::fail(std::string_view problem) const {
  log.fail(std::format("step {} of {} ({}{}{}) failed: {}", index + 1, route.steps.size(),
                       autotestStepName(step.kind), step.text.empty() ? "" : " ", step.text,
                       problem));
}

bool ensureAutotestGamepad(const AutotestHost& host, Controls& controls, RunLog& log) {
  const core::Result<bool> seen = controls.gamepad().ensure(*host.platform, *host.input);
  if (!seen) {
    log.fail(std::format("no virtual gamepad: {}", seen.error().message));
    return false;
  }
  return *seen;
}

bool StepContext::ensureGamepad() const {
  return ensureAutotestGamepad(host, controls, log);
}

} // namespace dwe::app
