#include "core/audio/StuckAudioExit.hpp"

#include <dwe/audio/output.hpp>
#include <dwe/core/log.hpp>

#include <cstdio>
#include <cstdlib>

#include "core/ui/Messages.hpp"

namespace dwe::app {

StuckAudioExit::~StuckAudioExit() {
  if (!audio::deviceOpenStuck()) {
    return;
  }
  core::logWarning("{}", messages::AudioStuckAtExit);
  std::fflush(stdout);
  std::fflush(stderr);
  std::_Exit(*exitCode_);
}

} // namespace dwe::app
