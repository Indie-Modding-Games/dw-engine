#pragma once

#include <memory>

#include "play/session/PlayCoop.hpp"
#include "play/session/PlayCore.hpp"
#include "play/session/PlayField.hpp"
#include "play/session/PlayHud.hpp"
#include "play/session/PlayMenus.hpp"
#include "play/session/PlayScenes.hpp"
#include "play/session/PlayState.hpp"
#include "play/session/PlayStory.hpp"
#include "play/session/PlayVenues.hpp"

namespace dwe::app {

// What lives as long as one game (apps/docs/architecture/save-and-load.md, 3.1), in the order it is
// built and, backwards, torn down. The play session's facets, its tick, its presenter and its
// controller all work on it.
struct PlayParts {
  PlayParts(const PlayContext& context, GameStart game, std::unique_ptr<FieldFeature> scene);
  PlayParts(const PlayParts&) = delete;
  PlayParts& operator=(const PlayParts&) = delete;
  PlayParts(PlayParts&&) = delete;
  PlayParts& operator=(PlayParts&&) = delete;
  ~PlayParts();

  PlayCore core;
  PlayScenes scenes;
  PlayHud hud;
  PlayStory story;
  PlayMenus menus;
  PlayVenues venues;
  PlayField field;
  PlayFlags flags;
  PlayRules rules;
  PlayCoop coop;
  PlayNotices notices;
};

} // namespace dwe::app
