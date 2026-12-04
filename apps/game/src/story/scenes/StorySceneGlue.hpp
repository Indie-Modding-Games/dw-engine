#pragma once

#include <dwe/input/input_state.hpp>

#include <cstdint>

#include "story/scenes/StoryBattles.hpp"
#include "story/scenes/StoryPartnerScenes.hpp"
#include "story/scenes/StoryScreens.hpp"
#include "story_gym.hpp"
#include "story_item_keeper.hpp"
#include "story_naming.hpp"
#include "story_shop.hpp"
#include "tournament/medals/StoryTournament.hpp"

namespace dwe::render {
class MapDepthLayers;
} // namespace dwe::render

namespace dwe::app {

// Story routine 21 (overworld.c: resetMapObjectAnimation): `count` map objects from `first` start
// their sprite animations over from the first frame.
void restartObjectAnimations(render::MapDepthLayers& layers, std::int64_t first,
                             std::int64_t count);

// The app's side of the story's scenes (session::StoryScenes): it starts the battles the story
// asks for on the battle screen and reports their outcome; the menus and the partner's scenes the
// app has no screen for yet close at once, logged.
class StorySceneGlue {
public:
  // The events take the battles the story asked for while they were held (StoryBattleHeld).
  explicit StorySceneGlue(modules::EventBus* events = nullptr) : battles_(events) {}

  void update(session::StoryScenes& scenes, BattleScreen& battle,
              const assets::DigimonTable* species, FieldFeature& scene);
  // A partner scene's end, kept until the next update reads it while the story waits on it.
  void onEvent(const PartnerSceneEnded& event) { partners_.onEvent(event); }
  // The save machine's close, kept until the next update reads it.
  void onEvent(const SaveMachineClosed& /*event*/) { menus_.saveMachineClosed = true; }
  // The battle screen's end, kept until the next update reads it.
  void onEvent(const BattleEnded& event) { battles_.onEvent(event); }
  // The screens the story's call_routines and partner routines open.
  void attach(const StoryScreens& screens);
  // The bird transport the story's BirdTransport screen opens (call_routine 10).
  void attachBirdTransport(features::bird_transport::BirdTransportPort* bird) {
    menus_.bird = bird;
  }
  // The naming box the story's renaming opens (call_routine 32).
  void attachNaming(NamingBox* box, session::GameSession* session) {
    menus_.naming.attach(box, session);
  }
  // One engine tick of the player's buttons for the story's naming box; true when it took them.
  bool pressNaming(const input::InputState& input) { return menus_.naming.press(input); }
  // The cups the story plays: ticked once per engine tick; their intro holds the field.
  [[nodiscard]] StoryTournament& tournament() { return tournament_; }
  [[nodiscard]] const StoryTournament& tournament() const { return tournament_; }
  [[nodiscard]] StoryBattles& battles() { return battles_; }

private:
  void updateScreens(session::StoryScenes& scenes);
  void takeScreens(session::StoryScenes& scenes, FieldFeature& scene);
  bool takeScreen(const session::StoryScreenRequest& screen, session::StoryScenes& scenes,
                  FieldFeature& scene);
  bool takeSaveMachine(const session::StoryScreenRequest& request);

  struct Menus {
    StoryShop shop;
    StoryItemKeeper itemKeeper;
    StoryGym gym;
    StoryNaming naming;
    features::bird_transport::BirdTransportPort* bird = nullptr;
    // Whether the story waits on the save machine.
    bool saveMachineWaits = false;
    bool saveMachineClosed = false;
  };

  StoryBattles battles_;
  StoryPartnerScenes partners_;
  StoryTournament tournament_;
  StoryScreens screens_;
  Menus menus_;
};

} // namespace dwe::app
