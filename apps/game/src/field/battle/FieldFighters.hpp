#pragma once

#include <dwe/game/field/field.hpp>

#include <glm/vec2.hpp>

#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "field/actors/FieldActor.hpp"
#include "field/actors/FieldCast.hpp"
#include "field/scene/FieldCore.hpp"
#include "fighter_figure.hpp"

namespace dwe::app {

struct BattleVisualsState;
class ClipSounds;
struct FieldCast;
struct FieldCore;
struct ItemSpritesState;
class MapNpcActors;
struct PartnerFollowLookState;
struct SpeciesModelsState;
struct TechniqueEffectsState;

// The bodies a battle holds now (the partner, no slot, the map's NPCs and the co-op allies by
// slot), as the battle left them: what the co-op host shows the guest of its battle.
struct HeldFigure {
  std::optional<std::int32_t> npc;
  FighterFigure figure;
};

class FieldFighters {
public:
  FieldFighters(FieldCore& core, FieldCast& cast, ClipSounds& clipSounds,
                MapNpcActors& mapNpcActors, SpeciesModelsState& speciesModelsState,
                PartnerFollowLookState& partnerFollowLookState,
                TechniqueEffectsState& techniqueEffectsState,
                BattleVisualsState& battleVisualsState, ItemSpritesState& itemSpritesState)
      : core_(core), cast_(cast), clipSounds_(clipSounds), mapNpcActors_(mapNpcActors),
        speciesModelsState_(speciesModelsState), partnerFollowLookState_(partnerFollowLookState),
        techniqueEffectsState_(techniqueEffectsState), battleVisualsState_(battleVisualsState),
        itemSpritesState_(itemSpritesState) {}
  // The battle holds the partner (no slot) or the map's NPC in this slot (MapDocument::npcs
  // index; NPCs can share a script id, never a slot): it stands,
  // faces and plays as the figure says, the field's motion (following, wandering, looking at the
  // player) set aside until releaseFighters. False when no such NPC is drawn.
  bool holdFighter(std::optional<std::int32_t> npc, const FighterFigure& figure);
  // The battle's time for the held fighters' clips, which run while the field waits.
  void runFighters(double seconds) { core_.frame.fighterSecondsDue += seconds; }
  // The field takes the fighters back where they stand; a fixed fight's enemies stay there for
  // the scene that follows (game::field::releasedNpcSpot).
  void releaseFighters(bool fixedFight = false);
  // Whose partner a battle's partner (fighter 0, no NPC slot) is drawn on: this game's own (none),
  // or in co-op another player's (apps/docs/architecture/multiplayer.md, §6 decision 3: the partner
  // of who started the battle fights), the one the scene draws for that player id.
  void setBattlePartner(std::optional<game::field::PlayerId> owner) { cast_.battlePartner = owner; }
  [[nodiscard]] std::optional<game::field::PlayerId> battlePartner() const {
    return cast_.battlePartner;
  }
  [[nodiscard]] std::vector<HeldFigure> heldFigures() const;
  // Starts a logic tick of every character on the field without moving it (Field::settle): each
  // tick begins with it, so a tick the field does not run draws them where they stand. The
  // battle's glides (battle_glide.hpp) move on by the tick's `seconds`.
  void settleActors(double seconds);

private:
  // The battle's hold on it ends where it stands; false when it held none.
  bool letGo(FieldActor& actor);
  // A co-op ally that ran off (FighterFigure::ranOff): let go, and drawn again only where its
  // player is.
  void letGoRanOff(FieldActor& actor, std::optional<std::int32_t> npc);
  FieldCore& core_;
  FieldCast& cast_;
  ClipSounds& clipSounds_;
  MapNpcActors& mapNpcActors_;
  SpeciesModelsState& speciesModelsState_;
  PartnerFollowLookState& partnerFollowLookState_;
  TechniqueEffectsState& techniqueEffectsState_;
  BattleVisualsState& battleVisualsState_;
  ItemSpritesState& itemSpritesState_;
};

} // namespace dwe::app
