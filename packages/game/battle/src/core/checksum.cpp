#include <Battle.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <type_traits>

#include "core/BattleCore.hpp"

namespace dwe::game::battle {

namespace {

// FNV-1a over the values, one by one as 64-bit numbers, so the hash does not depend on padding or
// on the machine's byte order.
class Hasher {
public:
  template <typename T>
    requires std::is_integral_v<T> || std::is_enum_v<T>
  void add(T value) {
    auto bits = static_cast<std::uint64_t>(value);
    for (int byte = 0; byte < 8; ++byte) {
      hash_ ^= bits & 0xFFU;
      hash_ *= Prime;
      bits >>= 8U;
    }
  }

  template <typename T>
  void add(const std::optional<T>& value) {
    add(value.has_value());
    if (value) {
      add(*value);
    }
  }

  void add(Point point) {
    add(point.x);
    add(point.z);
  }

  [[nodiscard]] std::uint64_t value() const { return hash_; }

private:
  static constexpr std::uint64_t Offset = 0xcbf29ce484222325ULL;
  static constexpr std::uint64_t Prime = 0x100000001b3ULL;
  std::uint64_t hash_ = Offset;
};

void addCommands(Hasher& hash, const CommandState& commands) {
  hash.add(commands.buffered);
  hash.add(commands.current);
  hash.add(commands.delay);
  hash.add(commands.changeTarget);
  hash.add(commands.savedChargeMode);
}

void addFighter(Hasher& hash, const Fighter& fighter) {
  hash.add(fighter.hp);
  hash.add(fighter.mp);
  hash.add(fighter.pendingDamage);
  hash.add(fighter.pendingMp);
  hash.add(fighter.position);
  hash.add(fighter.facing.x);
  hash.add(fighter.facing.z);
  hash.add(fighter.rootRemainder);
  hash.add(fighter.pose);
  hash.add(fighter.poseFrames);
  hash.add(fighter.target);
  hash.add(fighter.chasingAttacker);
  hash.add(fighter.chargeMode);
  hash.add(fighter.planned);
  hash.add(fighter.queuedMove);
  hash.add(fighter.moveRange);
  hash.add(fighter.outOfRangeFrames);
  hash.add(fighter.chargingUp);
  hash.add(fighter.coolingDown);
  hash.add(fighter.cooldown);
  hash.add(fighter.disobeyFrames);
  hash.add(fighter.disobeying);
  hash.add(fighter.attack.has_value());
  if (fighter.attack) {
    hash.add(fighter.attack->move);
    hash.add(fighter.attack->target);
    hash.add(fighter.attack->frame);
    hash.add(fighter.attack->released);
  }
  hash.add(fighter.knockedBack);
  hash.add(fighter.blocking);
  hash.add(fighter.struck);
  hash.add(fighter.invulnerableFrames);
  hash.add(fighter.incoming.size());
  const StatusState& status = fighter.status;
  hash.add(status.poisoned);
  hash.add(status.poisonFrames);
  hash.add(status.confused);
  hash.add(status.confusionFrames);
  hash.add(status.stunned);
  hash.add(status.stunFrames);
  hash.add(status.flattened);
  hash.add(status.flatFrames);
  hash.add(fighter.speedReserve);
  hash.add(fighter.buffsLeft);
  hash.add(fighter.buffPriority);
  hash.add(fighter.finisherProgress);
  hash.add(fighter.fainted);
  hash.add(fighter.shown.clip);
  hash.add(fighter.shown.frame);
}

void addOrder(Hasher& hash, const Order& order) {
  hash.add(order.slot);
  hash.add(order.target);
  hash.add(order.id);
}

void addFolder(Hasher& hash, const BattleState& state) {
  const FolderState& folder = *state.folder;
  hash.add(folder.nextOrder);
  for (std::size_t id = 0; id < folder.fighters.size(); ++id) {
    const FolderFighter& own = folder.fighters[id];
    hash.add(own.stance);
    hash.add(own.queue.size());
    for (const Order& order : own.queue) {
      addOrder(hash, order);
    }
    hash.add(own.active.has_value());
    if (own.active) {
      addOrder(hash, *own.active);
    }
    hash.add(own.phase);
    hash.add(own.phaseFrames);
    hash.add(own.phaseLength);
    hash.add(own.defenseBar);
    hash.add(own.restFrames);
    hash.add(own.brokenFrames);
    hash.add(own.brokenLength);
    hash.add(own.held);
    hash.add(own.committed);
    hash.add(own.lastEnd);
    hash.add(own.lastProblem);
    if (id < state.fighters.size()) {
      hash.add(state.fighters[id].moveScalePercent);
    }
  }
}

} // namespace

std::uint64_t BattleSurroundings::checksum() const {
  Hasher hash;
  hash.add(core().state.frame);
  hash.add(core().random.state());
  hash.add(core().result.has_value());
  for (const Fighter& fighter : core().state.fighters) {
    addFighter(hash, fighter);
  }
  addCommands(hash, core().state.commands);
  if (core().state.rival) {
    addCommands(hash, core().state.rival->commands);
  }
  hash.add(core().state.finisher.fighter);
  hash.add(core().state.finisher.auraFrames);
  hash.add(core().state.finisher.charge);
  hash.add(core().state.inFlight.size());
  for (const AttackInFlight& attack : core().state.inFlight) {
    hash.add(attack.attacker);
    hash.add(attack.defender);
    hash.add(attack.move);
    hash.add(attack.framesLeft);
    hash.add(attack.contacted);
    hash.add(attack.laterContacts.size());
  }
  hash.add(core().state.sharedCooldown);
  hash.add(core().state.rivalSharedCooldown);
  hash.add(core().state.hitsOff);
  if (core().state.matchClock) {
    hash.add(core().state.matchClock->seconds);
    hash.add(core().state.matchClock->frames);
  }
  if (core().state.folder) {
    addFolder(hash, core().state);
  }
  return hash.value();
}

} // namespace dwe::game::battle
