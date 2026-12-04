#pragma once

#include <dwe/game/field/field.hpp>
#include <dwe/session/game_session.hpp>

#include <span>

#include "field/FieldFeature.hpp"
#include "player_commands.hpp"

namespace dwe::app {

struct PlayParts;

// The play's logic tick (PlayStep, in the Simulation phase): the battle, or the field and the game
// time unless a menu, a scene or a screen holds them.
class PlayTick {
public:
  explicit PlayTick(PlayParts& parts) : parts_(parts) {}

  // One logic tick. A tick in which the field does not take the player's walk (a menu, a screen or
  // scene that runs instead, a gym course) drops the click-to-move target, so the player never
  // walks on to it afterwards. `guests`: each co-op guest's field intent on the host (#352), none
  // in a single-player game.
  void tick(const PlayerCommands& commands, std::span<const GuestFieldIntent> guests);

private:
  // The fishing map's water, after the field (fish.c: FISH_init).
  void tickWater();
  void tickSystems(const game::field::FieldInput& intent, const FishingButtons& fishing,
                   std::span<const GuestFieldIntent> guests);
  // The screens that tick beside the field; true when one of them holds it (a sleep, a cup).
  bool tickBesideField();
  // A care scene or a held screen runs instead of the field; true when one does.
  bool careSceneHolds(session::GameSession& session);
  // The evolution, a death or the ending, or the host's battle for a co-op guest, instead of the
  // field; true when one does.
  bool partnerSceneHolds(session::GameSession& session);
  void tickField(const game::field::FieldInput& intent, const FishingButtons& fishing,
                 std::span<const GuestFieldIntent> guests, session::GameSession& session);
  // The player's buttons less the confirm a script, an item or a care spot took.
  game::field::FieldInput takeConfirm(const game::field::FieldInput& intent);
  void runField(const game::field::FieldInput& intent, game::field::FieldInput fieldIntent,
                std::span<const GuestFieldIntent> guests, session::GameSession& session);

  PlayParts& parts_;
};

} // namespace dwe::app
