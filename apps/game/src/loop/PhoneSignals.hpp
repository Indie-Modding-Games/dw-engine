#pragma once

#include <BackgroundWatch.hpp>

#include "flow/PlayFlow.hpp"

namespace dwe::script {
class ScriptVm;
} // namespace dwe::script

namespace dwe::app {

class SafeArea;

// What only a phone tells the game: that the app goes to the background, where the system may close
// it (the recovery point, apps/docs/architecture/save.md), and the screen's cut-outs. On a desktop
// the console and the routes make them up: app_background("") and safe_area("90 0 0 0"), left, top,
// right and bottom in pixels.
class PhoneSignals {
public:
  PhoneSignals(const PlayFlow& flow, script::ScriptVm& scripts, SafeArea& safeArea);

private:
  platform::BackgroundWatch background_;
};

} // namespace dwe::app
