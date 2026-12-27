#pragma once

#include <Battle.hpp>
#include <CoopBattle.hpp>
#include <CoopMapLead.hpp>
#include <CoopProtocol.hpp>
#include <EventBus.hpp>

#include <cstdint>
#include <optional>
#include <vector>

#include "battle/screen/BattleScreen.hpp"
#include "coop/battle_view/CoopBattleCues.hpp"
#include "coop/battles/BattleRole.hpp"

namespace dwe::app {

// The players whose partner is a species some player here lacks (docs/architecture/multiplayer.md,
// "Installed species"): each fights on its own game, by the ids of the battles' links.
struct BattlesApart {
  std::vector<game::coop::PlayerId> players;
  // Where every other player stands, and whether it fights.
  std::vector<game::coop::MapPresence> others;
  net::Millis now{0};
};

// What HostBattles keeps between ticks, and the steps of its tick (HostBattles.cpp, HostDuels.cpp).
struct HostBattleState {
  std::vector<CoopBattlePeer> peers;
  std::vector<game::coop::PlayerId> here;
  std::uint64_t ticks = 0;
  game::coop::BattleReferee referee;
  std::uint32_t frames = 0;
  game::coop::NpcEngagements* engagements = nullptr;
  std::optional<game::battle::CoopLevel> sessionLevel;
  BattlesApart apart;
  // The wild enemies those players fight on this game's map.
  game::coop::NpcEngagements apartFights;
  // The enemies of the battle this game runs for the others.
  std::vector<std::int16_t> runningEnemies;
  // Where it tells the end of one (CoopEnemiesRanHere).
  modules::EventBus* events = nullptr;
  // What its battle's frames started.
  CoopCueRecorder cues;
  // The running duel and how the last one ended.
  std::optional<std::uint32_t> duel;
  std::optional<DuelEnded> duelEnded;
};

void receive(HostBattleState& s, PlaySession& play);
void followOwnBattle(HostBattleState& s, PlaySession& play);
void answer(HostBattleState& s, PlaySession& play, game::coop::PlayerId from,
            const game::coop::BattleAsk& ask);
[[nodiscard]] bool refuses(HostBattleState& s, PlaySession& play, game::coop::PlayerId from,
                           const game::coop::BattleAsk& ask);
void startAsked(HostBattleState& s, PlaySession& play, game::coop::PlayerId from,
                const game::coop::BattleAsk& ask);
void apply(HostBattleState& s, PlaySession& play, game::coop::PlayerId from,
           const game::coop::BattleAction& action);
void endBattle(HostBattleState& s, PlaySession& play);
void endDuel(HostBattleState& s, PlaySession& play, game::coop::PlayerId starter,
             game::coop::PlayerId rival);
[[nodiscard]] bool duelAllows(const BattleScreen& screen, game::coop::PlayerId from,
                              game::coop::BattleActionKind kind);
[[nodiscard]] game::coop::BattleBegin beginOf(HostBattleState& s, PlaySession& play,
                                              game::coop::PlayerId starter, std::uint32_t ask);
[[nodiscard]] game::coop::BattleFrame frameOf(HostBattleState& s, const PlaySession& play,
                                              game::coop::PlayerId to);
void sendTo(HostBattleState& s, game::coop::PlayerId to, game::coop::Message message);
void sendAll(HostBattleState& s, const game::coop::Message& message);

} // namespace dwe::app
