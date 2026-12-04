#pragma once

#include <dwe/game/battle/battle.hpp>
#include <dwe/game/battle/events.hpp>
#include <dwe/game/coop/battle.hpp>
#include <dwe/game/coop/protocol.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "CoopSessions.hpp"
#include "coop/battle_view/CoopBattleCues.hpp"

// One co-op battle shared by the room's host and guest as runGame's CoopBattles shares it, without
// the battle screen: the host's battle runs with the guest's partner as its ally under the
// referee, its frames and cues go over the room's gameplay bridges, and the guest follows them
// with its mirror and cue follower and commands its partner with its mirror's actions.
namespace dwe::app::test {

// What one side saw of the battle.
struct SharedBattleView {
  // Each frame's attacks started, landed and struck, as much as the guest's cue follower
  // rebuilds of them.
  std::vector<std::string> attacks;
  // Each frame's fighters' HP, in fighter order.
  std::vector<std::vector<std::int32_t>> hp;
  // Every frame's fighters' HP, MP and whether they are down, then the outcome, hashed.
  std::uint64_t digest = 14'695'981'039'346'656'037ULL;
  std::optional<game::coop::BattleOutcome> outcome;
};

// The guest's partner as its offer for the host's battles carries it.
[[nodiscard]] game::coop::BattleFighterProfile offeredPartnerOf(WindowlessGame& game);
// A host's battle (the battle tests' made-up duel) with `fighter` beside its partner, of `owner`.
[[nodiscard]] game::battle::Battle allyBattleOf(const game::coop::BattleFighterProfile& fighter,
                                                game::coop::PlayerId owner);

struct CoopSharedBattle {
  // `battle` has the guest's partner as its ally.
  CoopSharedBattle(CoopSessions& room, game::battle::Battle battle);

  // The guest offers its partner for the host's battles; the host's referee takes the offer.
  void offer(const game::coop::BattleFighterProfile& fighter);
  // The host's battle begins on map `mapId` with the guest's partner beside its own.
  void begin(std::string mapId);
  // `count` frames of the host's battle, each sent to the guest and followed there.
  void play(int count);
  // The guest commands its partner; the host applies it if the referee allows it.
  void guestCommands(game::battle::Command command) const;
  // The host's battle runs to its end, which goes to the guest.
  void finish(std::int64_t limit = 20'000);
  // The guest dropped mid-battle: its partner runs off the host's battle, and the guest's mirror
  // lets the host's battle go.
  void guestDropped();

  CoopSessions* room;
  game::battle::Battle battle;
  game::battle::FighterId ally = 0;
  game::coop::BattleReferee referee;
  game::coop::BattleMirror mirror;
  CoopCueRecorder recorder;
  CoopCueFollower follower;
  std::uint32_t frames = 0;
  // The guest's commands the host's battle took.
  int commands = 0;
  SharedBattleView host;
  SharedBattleView guest;
};

} // namespace dwe::app::test
