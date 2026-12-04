#pragma once

#include <FeatureLifecycle.hpp>

#include "flow/MovieFlow.hpp"
#include "loop/FrameState.hpp"
#include "net/CoopLink.hpp"
#include "net/VersusLink.hpp"

namespace dwe::app {

// Each tick's links stage: the versus, the co-op lobby, the rooms and the bridges; then the
// "Press Start" screen's wait for the boot movie.
class LinkTick final : public modules::FeatureLifecycle {
public:
  struct Deps {
    input::InputState& input;
    VersusLink& versus;
    CoopLink& coop;
    MovieFlow& movies;
    TitleScreen& title;
  };

  LinkTick(const Deps& deps, const FrameState& state) : deps_{deps}, state_{state} {}

  void onTick(modules::TickPhase phase) override {
    if (phase != modules::TickPhase::Network || state_.tickHeld) {
      return;
    }
    deps_.versus.tick(deps_.input);
    deps_.coop.tick();
    deps_.movies.idle(deps_.title.landing());
  }

private:
  Deps deps_;
  const FrameState& state_;
};

} // namespace dwe::app
