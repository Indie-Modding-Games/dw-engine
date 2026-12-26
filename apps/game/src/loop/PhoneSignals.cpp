#include "loop/PhoneSignals.hpp"

#include <ScriptVm.hpp>

#include <string_view>

#include "platform/SafeArea.hpp"
#include "play/session/PlaySession.hpp"

namespace dwe::app {

PhoneSignals::PhoneSignals(const PlayFlow& flow, script::ScriptVm& scripts, SafeArea& safeArea)
    : background_{[&flow] {
        if (const PlaySession* play = flow.playing()) {
          play->keepRecoveryPoint();
        }
      }} {
  scripts.bindCommand("app_background",
                      [](std::string_view) { platform::BackgroundWatch::sendToBackground(); });
  scripts.bindCommand("safe_area",
                      [&safeArea](std::string_view sides) { safeArea.pretend(sides); });
}

} // namespace dwe::app
