#pragma once

#include <FieldBodies.hpp>

#include <cstdint>

namespace dwe::game::field {

class Field;

// Whether the game time runs while a care scene holds the player (partner.c: the care states keep
// it running; partnerTickSleep stops it).
enum class CareClock : std::uint8_t { Runs, Stops };

// What an item's notice holds the player for (tamer.c: tamerTickPickupItem, the player's state 7,
// for an item on the ground; tamerTickTakeChest, state 14, for a chest).
enum class ItemHold : std::uint8_t { None, Ground, Chest };

// What holds the player and the partner in place of the free field: a script, a care scene or an
// item's notice.
class FieldHolds {
public:
  FieldHolds(Field& field, const FieldBodies& bodies) : field_(&field), bodies_(&bodies) {}

  // A script holds the player and the partner (script_interp.c: scriptPauseGame, overworld.c:
  // setMovementEnabled): no input, no following, no triggers and no game time, and the camera
  // stays where it is. The script moves them and picks their clips (ScriptedActor). Letting go
  // gives them, the camera and the clock back (script_interp.c: tickScript).
  void holdForScript(bool held);
  [[nodiscard]] bool heldByScript() const { return script_; }
  // A care scene holds the player while the game time runs (partner.c: partnerTickFeedItem and the
  // other partner states that set tamer state 6): no input, no triggers and no following; the
  // camera stays on the player unless panCameraByScript moves it, and comes back on release. The
  // partner stands unless a care walk moves it. A sleep holds them with the game time stopped
  // (partner.c: partnerTickSleep, stopGameTime), which also slides the HUD off.
  void holdForCare(bool held, CareClock clock = CareClock::Runs);
  [[nodiscard]] bool heldForCare() const { return care_; }
  // An item's notice holds the player, who stands, while the game time and the NPCs run on (in the
  // player's states of the notices tamerTickOverworld goes on with the field; only the player
  // waits). For an item on the ground the partner follows as ever (partner.c: partnerTickNormal);
  // for a chest it stands (tamerTickTakeChest: partnerSetState(0xb), partnerTickIdle) until let go
  // (partnerSetState(1)). ItemHold::None lets go.
  void holdForItem(ItemHold hold);
  [[nodiscard]] ItemHold heldForItem() const { return item_; }
  // Leaving, changing or waiting for a map, a choice, a script, care or an item hold: no player
  // walks.
  [[nodiscard]] bool worldHeld() const;
  // The tick of the hold on, if any, or of the player's ride; whether one held the field.
  bool tick(float seconds, bool wasFollowing);

private:
  void standPlayer();
  void tickScripted(float seconds);
  void tickCare(float seconds);
  void tickItemHold(float seconds, bool wasFollowing);

  Field* field_;
  const FieldBodies* bodies_;
  bool script_ = false;
  bool care_ = false;
  CareClock careClock_ = CareClock::Runs;
  ItemHold item_ = ItemHold::None;
};

} // namespace dwe::game::field
