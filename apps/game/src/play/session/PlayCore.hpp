#pragma once

#include <memory>

#include "field/FieldFeature.hpp"
#include "mode_options.hpp"
#include "play/RulesetSpecies.hpp"
#include "play/session/PlayContext.hpp"
#include "session_start.hpp"

namespace dwe::app {

// What the rest of the game is built on: the app's context, the game's session and systems, the
// field and the ruleset's species and mode options.
struct PlayCore {
  PlayCore(const PlayContext& playContext, GameStart started, std::unique_ptr<FieldFeature> field);

  PlayContext context;
  GameStart game;
  std::unique_ptr<FieldFeature> scene;
  RulesetSpecies species;
  ModeOptions modeOptions;
  Composition& composition;
};

} // namespace dwe::app
