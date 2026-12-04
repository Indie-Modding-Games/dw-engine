#pragma once

#include <dwe/session/story_scenes.hpp>

#include "field/FieldFeature.hpp"
#include "play/PlayEvents.hpp"
#include "story/scenes/StoryScreens.hpp"

namespace dwe::app {

// The partner scenes the story asks for (session::StoryScenes::takePartnerScene), played on their
// screens while the story waits for their end.
class StoryPartnerScenes {
public:
  void attach(const StoryPartnerScreens& screens) { screens_ = screens; }
  // A partner scene's end, kept until the next update reads it while the story waits on it.
  void onEvent(const PartnerSceneEnded& event);
  // The ends of the scenes the story waits on, then the next scene it asks for.
  void update(session::StoryScenes& scenes, FieldFeature& scene);

private:
  // Whether a screen plays the scene; the story then waits on it.
  bool play(game::story::PartnerScene partner, session::StoryScenes& scenes, FieldFeature& scene);

  struct Scenes {
    bool death = false;
    bool curling = false;
    bool boss = false;
    bool ending = false;
  };

  StoryPartnerScreens screens_;
  // The scenes the story waits on.
  Scenes waits_;
  // The partner scenes that ended since the update last read them (PartnerSceneEnded).
  Scenes ended_;
};

} // namespace dwe::app
