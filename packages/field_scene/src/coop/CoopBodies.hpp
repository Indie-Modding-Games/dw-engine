#pragma once

#include <CoreError.hpp>
#include <Field.hpp>
#include <SceneWorld.hpp>

#include <cstdint>
#include <optional>
#include <string_view>

#include "coop/CoopBody.hpp"

namespace dwe::app {

struct FieldCast;
struct FieldCore;
class SpeciesModels;
struct SpeciesModelsState;

class CoopBodies {
public:
  CoopBodies(FieldCore& core, FieldCast& cast, SpeciesModels& speciesModels,
             SpeciesModelsState& speciesModelsState)
      : core_(core), cast_(cast), speciesModels_(speciesModels),
        speciesModelsState_(speciesModelsState) {}
  // Adds and renders guest `id` of a co-op game as a field body of its own, with its partner of
  // `partnerSpecies` following it (none when empty). The host uses this for each guest that
  // completed the handshake. Calling it again adds only what is missing.
  core::Result<void> addCoopGuest(game::field::PlayerId id, std::string_view partnerSpecies = {});
  // Takes another player of a co-op game and its partner out of this scene, its field body too
  // (the player left the session): nothing of it stays drawn.
  void removeCoopPlayer(game::field::PlayerId id);
  // Hides or shows guest `id`'s field body and its partner (CoopHostWorld::away); a partner the
  // battle holds stays the battle's.
  void showCoopGuest(game::field::PlayerId id, bool shown);
  // Presents another player `id` of a co-op game and its partner (of `partnerSpecies`) as the host
  // reported them, already smoothed for this frame. Render-only: no collision, triggers or world
  // simulation of this instance takes them in; a missing state hides that body.
  // `playerClip` and `partnerClip` are what their owner's scripts play on them (a gym course).
  core::Result<void> presentCoopPlayer(game::field::PlayerId id,
                                       std::optional<game::field::CharacterState> player,
                                       std::optional<game::field::CharacterState> partner = {},
                                       std::string_view partnerSpecies = {},
                                       std::optional<game::field::PlayedClip> playerClip = {},
                                       std::optional<game::field::PlayedClip> partnerClip = {});
  // None while this scene draws no body for `id`.
  [[nodiscard]] std::optional<scene::Entity> coopPlayerEntity(game::field::PlayerId id) const;
  // Empty while that player has no partner.
  [[nodiscard]] std::string_view coopPartnerSpecies(game::field::PlayerId id) const;
  // Another co-op player's body as the three above (BattleScreen::startThrow: that player's throw
  // in a battle on this game): a scene clip held over its motion, until none gives it back;
  // false when this scene draws no body for `id`.
  bool playCoopPlayerClip(game::field::PlayerId id, std::optional<std::uint32_t> clip);
  [[nodiscard]] bool coopPlayerClipPlayedThrough(game::field::PlayerId id) const;

private:
  core::Result<void> addCoopGuestPlayer(game::field::PlayerId id, CoopBody& body);
  void placeCoopProxy(scene::Entity entity, const game::field::CharacterState& state,
                      std::optional<game::field::PlayedClip> clip);
  core::Result<void> loadCoopPartner(CoopPartner& partner, scene::Entity entity,
                                     std::string_view species);
  FieldCore& core_;
  FieldCast& cast_;
  SpeciesModels& speciesModels_;
  SpeciesModelsState& speciesModelsState_;
};

} // namespace dwe::app
