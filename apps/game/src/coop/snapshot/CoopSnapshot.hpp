#pragma once

#include <dwe/game/coop/authority.hpp>
#include <dwe/game/coop/protocol.hpp>
#include <dwe/game/field/field.hpp>

#include <span>

namespace dwe::app {

// Clips past 16 bits are not sent.
[[nodiscard]] std::optional<game::coop::ActionClip>
coopActionOf(std::optional<game::field::PlayedClip> clip);
[[nodiscard]] std::optional<game::field::PlayedClip>
playedClipOf(std::optional<game::coop::ActionClip> action);

// What this game's own scenes play on its player and partner (PlayerSceneClip::playerHeldClip,
// partnerSceneClip: eating, sleeping, a praise, a toilet, fishing...); a script's clip goes first.
struct CoopSceneClips {
  std::optional<game::field::PlayedClip> player;
  std::optional<game::field::PlayedClip> partner;
};
[[nodiscard]] std::optional<game::coop::ActionClip>
coopActionOf(std::optional<game::field::PlayedClip> scripted,
             std::optional<game::field::PlayedClip> scene);

// Where a player's held partner stands, on the player's map. The pose's teleports stay 0.
[[nodiscard]] game::coop::PlayerPose heldPartnerPose(const game::coop::PlayerState& state);

[[nodiscard]] core::Result<game::coop::EntityState>
toCoopEntityState(std::uint16_t networkId, game::coop::PlayerId owner, game::coop::EntityRole role,
                  const game::field::CharacterState& state);

// Captures every player and partner of one authoritative field tick (network ids 2n+1 for player
// n and 2n+2 for its partner: 1 and 2 the host's, 3 and 4 the first guest's). NPCs are not
// replicated yet.
// `away` (CoopHostWorld::away) are left out, so the guests do not draw them.
[[nodiscard]] core::Result<game::coop::Snapshot>
makeCoopSnapshot(const game::field::Field& field, std::string mapId, std::uint32_t worldTick,
                 std::uint32_t acknowledgedCommand, std::span<const game::coop::PlayerId> away = {},
                 const CoopSceneClips& own = {});

// The NPCs of the map a guest leads (#450), the way a host snapshot lists them: none and not whole
// when they do not fit one datagram.
[[nodiscard]] game::coop::LeadNpcs makeCoopLeadNpcs(const game::field::Field& field,
                                                    std::string mapId, game::coop::PlayerId lead,
                                                    std::uint32_t tick);

} // namespace dwe::app
