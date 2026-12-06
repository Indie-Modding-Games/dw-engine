#pragma once

#include <BossArrival.hpp>
#include <RenderCamera.hpp>
#include <RulesetRandom.hpp>
#include <SceneWorld.hpp>
#include <SessionStoryProps.hpp>

#include <cstdint>
#include <optional>
#include <string>

namespace dwe::game::story {
class SoundPort;
} // namespace dwe::game::story

namespace dwe::modules {
class EventBus;
} // namespace dwe::modules

namespace dwe::app {

class FieldFeature;

// The arrival's sounds on the story's sound port: the held one (playSound2: the hum, then the
// rise) and the others.
class BossArrivalSounds {
public:
  // None plays without a port.
  void setPort(game::story::SoundPort* sound) { sound_ = sound; }
  void play(const game::field::BossArrivalCues& cues);
  void stop();

private:
  game::story::SoundPort* sound_ = nullptr;
  std::optional<std::int64_t> held_;
};

// The app's side of the final boss's charge (story routine 40: eab.c: EAB_startBuildup) and arrival
// (the partner's routine 8: EAB_tick, EAB_tickSpawn) over game::field::BossArrival, stepping once
// an original frame. The charge keeps the boss off the drawn map, draws the rings of ETCHI\BOSS_EFE
// round where it stands and plays the hum. The arrival blacks the screen out, shows the boss alone
// on black (FieldStage) with the camera going round it, the rings, the light squares and its
// animations and sounds, and then gives the field back. Entering a map takes it all away.
class BossArrivalScene {
public:
  // The scene must outlive this object. events: where the arrival's end is published
  // (PartnerSceneEnded); nullptr publishes nothing.
  BossArrivalScene(FieldFeature& scene, modules::EventBus* events);

  // Where the hum and the other sounds play; none plays without it.
  void setSound(game::story::SoundPort* sound) { sounds_.setPort(sound); }

  // Routine 40's request.
  void startBuildup(const session::BossBuildupStarted& request);
  // The partner's routine 8 (tamer.c: tamerTickMachinedramonSpawn): the boss is the charge's, or
  // the map's first NPC (ENTITY_TABLE[2]).
  void startArrival();
  // Steps the charge by the frame's time, unless paused.
  void advance(double seconds);
  // Hands the scene this frame's rings, hidden boss and stage.
  void show();

private:
  void play(const game::field::BossArrivalCues& cues);
  // Publishes the arrival's end once it is over while the story waits on it.
  void settle();
  [[nodiscard]] std::optional<scene::Entity> boss() const;
  void leaveMapIfChanged();
  void showStage(std::optional<scene::Entity> entity);

  FieldFeature* scene_;
  modules::EventBus* events_;
  BossArrivalSounds sounds_;
  game::field::BossArrival arrival_;
  // The boss's script id and the map it charges on.
  std::optional<std::int64_t> character_;
  std::string mapId_;
  double seconds_ = 0.0;
  // Whether the field shows this scene's stage, to give it back once.
  bool staged_ = false;
  // Whether the story waits for the arrival.
  bool waiting_ = false;
  // rand() for renderWireframed's grey.
  ruleset::Random wireRandom_{0};
};

} // namespace dwe::app
