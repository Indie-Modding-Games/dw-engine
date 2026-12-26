#pragma once

#include <Battle.hpp>
#include <CoopBattle.hpp>
#include <CoopProtocol.hpp>

#include <optional>
#include <span>
#include <vector>

#include "battle/screen/BattleScreen.hpp"

namespace dwe::app {

class PlaySession;

// The partners the guests offer for the battles this game runs (docs/architecture/
// coop-combat.md §3), on this tick: every guest standing on this map and offering it (free of
// menus, scenes and battles) fights beside the starter's partner; every other guest here helps.
class BattleOffers {
public:
  BattleOffers(const game::coop::BattleReferee& referee, const PlaySession& play,
               std::span<const game::coop::PlayerId> here,
               std::optional<game::battle::CoopLevel> sessionLevel,
               std::span<const game::coop::PlayerId> apart)
      : referee_{&referee}, play_{&play}, here_{here}, sessionLevel_{sessionLevel}, apart_{apart} {}

  // A partner here dies or waits to be reborn: the battles wait.
  [[nodiscard]] bool partnersDying() const;
  // The guests whose partners join a battle `starter` begins: not those that fight apart, and none
  // when `starter` does.
  [[nodiscard]] std::vector<BattleScreen::CoopAlly> freeAllies(game::coop::PlayerId starter) const;
  // Seats `allies` in the next battle `starter` begins and scales its enemies by them and the
  // helpers (coop-difficulty.md: the host's coop_difficulty).
  void seat(BattleScreen& screen, game::coop::PlayerId starter,
            std::vector<BattleScreen::CoopAlly> allies) const;

private:
  [[nodiscard]] bool here(game::coop::PlayerId player) const;
  [[nodiscard]] game::battle::CoopScaling
  scalingOf(game::coop::PlayerId starter, std::span<const BattleScreen::CoopAlly> allies) const;

  const game::coop::BattleReferee* referee_;
  const PlaySession* play_;
  std::span<const game::coop::PlayerId> here_;
  std::optional<game::battle::CoopLevel> sessionLevel_;
  std::span<const game::coop::PlayerId> apart_;
};

} // namespace dwe::app
