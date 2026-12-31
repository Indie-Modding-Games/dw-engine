#include "VersusFeature.hpp"

#include <memory>

#include "versus/match/VersusScreen.hpp"

namespace dwe::app {

std::unique_ptr<VersusFeature> VersusFeature::create(VersusDeps deps) {
  return std::unique_ptr<VersusFeature>{new VersusFeature{deps}};
}

VersusFeature::VersusFeature(const VersusDeps& deps)
    : screen_{std::make_unique<VersusScreen>(deps.files, deps.options, deps.keepsSaves, deps.ui,
                                             deps.renderer, deps.audio, deps.drawnClips)} {}

VersusFeature::~VersusFeature() = default;

core::Result<void> VersusFeature::addRoutes(routing::CommandRouter& /*router*/) {
  return {};
}

} // namespace dwe::app
