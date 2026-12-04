#pragma once

#include <dwe/scene/world.hpp>

#include <utility>
#include <vector>

#include "field/actors/FieldCast.hpp"
#include "place_command.hpp"

namespace dwe::app {

class ActorAnimation;
class ActorPoses;
class ClipSounds;
struct FieldCast;
struct FieldCore;
class SpeciesModels;
class TimeOfDayLight;

class MapNpcActors {
public:
  MapNpcActors(FieldCore& core, FieldCast& cast, SpeciesModels& speciesModels,
               ActorPoses& actorPoses, ActorAnimation& actorAnimation, ClipSounds& clipSounds,
               TimeOfDayLight& timeOfDayLight)
      : core_(core), cast_(cast), speciesModels_(speciesModels), actorPoses_(actorPoses),
        actorAnimation_(actorAnimation), clipSounds_(clipSounds), timeOfDayLight_(timeOfDayLight) {}
  // The NPCs the story took off the map without unloading them (isOnMap = 0: eab.c:
  // EAB_startBuildup), not drawn until replaced; their owner sets them every frame.
  void setHiddenNpcs(std::vector<scene::Entity> npcs) { cast_.hiddenNpcs = std::move(npcs); }
  // Puts a character at a ground point and facing at once, at the height it stands
  // (Field::placeAt); false when the map has no NPC with that script id.
  bool place(const Placement& placement);
  // The map's NPCs drawn as their species with models/partner's animations:
  // loaded when the story puts one on the map, dropped when it goes.
  void followNpcs();
  // Drops the actors of the NPCs that left the map since (gone_actors.hpp).
  void forgetGoneNpcs();
  void drawNpcs(double animationSeconds, float alpha);
  // FieldStage::shownNpc, while the scenery is hidden.
  void drawShownNpc(double animationSeconds, float alpha);

private:
  FieldCore& core_;
  FieldCast& cast_;
  SpeciesModels& speciesModels_;
  ActorPoses& actorPoses_;
  ActorAnimation& actorAnimation_;
  ClipSounds& clipSounds_;
  TimeOfDayLight& timeOfDayLight_;
};

} // namespace dwe::app
