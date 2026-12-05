#pragma once

namespace dwe::app {

class ActorPoses;
struct FieldCast;
struct FieldCore;
struct FieldGraphicsState;
class ItemSprites;
struct TimeOfDayLightState;

class CharacterShadows {
public:
  CharacterShadows(FieldCore& core, FieldCast& cast, ActorPoses& actorPoses,
                   ItemSprites& itemSprites, TimeOfDayLightState& timeOfDayLightState,
                   FieldGraphicsState& fieldGraphicsState)
      : core_(core), cast_(cast), actorPoses_(actorPoses), itemSprites_(itemSprites),
        timeOfDayLightState_(timeOfDayLightState), fieldGraphicsState_(fieldGraphicsState) {}
  // The characters' shadows under the models (drop_shadow.c: renderDropShadow), with the sun's
  // when the option wants it.
  void drawShadows(float alpha);

private:
  FieldCore& core_;
  FieldCast& cast_;
  ActorPoses& actorPoses_;
  ItemSprites& itemSprites_;
  TimeOfDayLightState& timeOfDayLightState_;
  FieldGraphicsState& fieldGraphicsState_;
};

} // namespace dwe::app
