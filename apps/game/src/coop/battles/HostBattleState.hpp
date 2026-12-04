#pragma once

#include <CoopProtocol.hpp>
#include <EventBus.hpp>
#include <dwe/game/battle/battle.hpp>
#include <dwe/game/coop/battle.hpp>
#include <dwe/game/coop/map_lead.hpp>

#include <cstdint>
#include <optional>
#include <vector>

#include "battle/screen/BattleScreen.hpp"
#include "coop/battle_view/CoopBattleCues.hpp"
#include "coop/battles/BattleRole.hpp"

namespace dwe::app {

// What HostBattles keeps between ticks, and the steps of its tick (HostBattles.cpp, HostDuels.cpp).
struct HostBattleState {
  std::vector<CoopBattlePeer> peers;
  std::vector<game::coop::PlayerId> here;
  std::uint64_t ticks = 0;
  game::coop::BattleReferee referee;
  std::uint32_t frames = 0;
  game::coop::NpcEngagements* engagements = nullptr;
  std::optional<game::battle::CoopLevel> sessionLevel;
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
