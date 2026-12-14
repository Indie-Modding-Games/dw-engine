#pragma once

#include <cstdint>
#include <functional>
#include <string_view>

#include "../bench.hpp"
#include "../fixture.hpp"
#include "classic/classic.hpp"

namespace battle_test {

using Change = std::function<void(Bench&)>;

// The damage a partner's hit with `move` leaves pending on the enemy (level 1: it always hits).
inline std::int32_t hitDamage(std::string_view move, const Change& change = {},
                              bool firstHit = false) {
  BattleSetup setup = duel(evenStats(500, 200), evenStats(500, 200));
  Bench bench{setup};
  bench.fighter(1).combatant.level = 1;
  if (change) {
    change(bench);
  }
  BattleContext context = bench.context();
  AttackInFlight attack =
      releasedAttack(PartnerId, 1, Bench::move(move), bench.fighter(PartnerId).position);
  attack.firstHit = firstHit;
  handleOriginalAttack(context, attack);
  return bench.fighter(1).pendingDamage;
}

} // namespace battle_test
