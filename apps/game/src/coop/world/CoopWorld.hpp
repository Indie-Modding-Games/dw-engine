#pragma once

#include <dwe/game/coop/protocol.hpp>
#include <dwe/game/field/field.hpp>

#include <span>
#include <string_view>

#include "coop/world/CoopGuestWorld.hpp"
#include "coop/world/CoopHostWorld.hpp"
#include "coop/world/CoopWorldShare.hpp"

namespace dwe::app {

class FieldFeature;
struct PresentedCoopWorld;

// The presence check of what is shared per map, such as battles (#351): whether `player` stands on
// `field`'s map by the session's presence query (`here`: the host's WorldAuthority::playersOn or a
// guest's CoopGameplayBridge::playersOn, for that map), with the field not between maps.
[[nodiscard]] bool coopPlayerHere(const game::field::Field& field,
                                  std::span<const game::coop::PlayerId> here,
                                  game::coop::PlayerId player);

// The guest's side, against its scene: the host's move of its player, before the field tick. While
// `ownDeath` (PlaySession::ownDeathHoldsMap) the move waits: the guest's partner dies and is reborn
// on its own wake map, as in its solo game.
void applyCoopMove(FieldFeature& scene, CoopGuestWorld& guest, bool ownDeath);

// The other players' doors and mechanisms on this game's map (#357), as its own scripts' edits.
void applyCoopMapEdits(FieldFeature& scene, std::span<const game::coop::WorldEdit> edits);

// A guest draws the other players of the session as the host's snapshot smoothed for this frame
// shows them (`world`; none before the first): each player and its partner by id, hidden while
// the guest is not on that map, and gone once the roster no longer lists the player.
// `hostPartner` is the host's partner species for a roster that does not give it.
void presentCoopPlayers(FieldFeature& scene, const PresentedCoopWorld* world,
                        const CoopGuestWorld& guest, std::string_view hostPartner,
                        std::span<const game::coop::PlayerId> fighting);

} // namespace dwe::app
