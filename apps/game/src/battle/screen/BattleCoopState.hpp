#pragma once

#include <dwe/game/battle/battle.hpp>
#include <dwe/game/battle/coop_scaling.hpp>
#include <dwe/game/battle/items.hpp>
#include <dwe/game/coop/protocol.hpp>
#include <dwe/session/battle_adapter.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace dwe::app {

// Co-op: the other players' partners that join the next field battle beside the fighting one
// (apps/docs/architecture/coop-combat.md §4): a guest's (its visitor) or this game's own (no
// visitor, in a guest's battle). CoopBattles keeps it current; none in the original's battles,
// the cups' and versus matches, nor a battle without the tamer.
struct BattleCoopAlly {
  game::coop::PlayerId owner = game::coop::HostPlayerId;
  std::optional<session::VisitingPartner> visitor;
};

// Co-op battles (battle_screen_coop.cpp; apps/docs/architecture/multiplayer.md, §6 decision 3).
struct BattleCoopState {
  // A visitor's battle (visiting()), its result for the visitor's game, and the NPCs it took off.
  bool visiting = false;
  std::optional<game::battle::BattleResult> visitorResult;
  std::vector<std::int32_t> leftMap;
  std::optional<game::battle::Outcome> outcome;
  // setCoopAllies; the partner this game's player commands (the partner, or in a visitor's battle
  // its own ally, or none); the allies' results.
  std::vector<BattleCoopAlly> allies;
  game::coop::PlayerId visitorOwner = game::coop::GuestPlayerId;
  game::battle::CoopScaling scaling;
  std::optional<game::battle::FighterId> localFighter;
  std::optional<game::coop::PlayerId> duelRival;
  std::optional<game::battle::BattleResult> duelResult;
  std::vector<game::battle::AllyResult> allyResults;
  bool shared = false;
  bool npcsMirrored = false;
};

struct BattleThrownSprite {
  std::int32_t icon = 0;
  std::uint8_t palette = 0;
  std::optional<game::battle::ItemFlight> flight;
  // Whose player threw it (co-op: this player's own ally).
  game::battle::FighterId thrower = game::battle::PartnerId;
  // Co-op: the other player whose hand holds it (none: this game's own player's).
  std::optional<game::coop::PlayerId> hand;
  std::uint16_t serial = 0;
  std::string item;
  std::optional<game::battle::FighterId> target;
};

struct BattleLandedThrow {
  game::coop::BattleThrow thrown;
  std::int32_t framesLeft = 0;
};

// The item the player threw, while it is in the hand or on its way, and whether the throw's clip
// still plays.
struct BattleThrowState {
  std::optional<BattleThrownSprite> thrown;
  std::uint16_t throwSerial = 0;
  std::vector<BattleLandedThrow> landedThrows;
  bool playerThrowing = false;
  // Co-op: the other players whose throw's clip still plays.
  std::vector<game::coop::PlayerId> coopThrowing;
};

} // namespace dwe::app
