#pragma once

#include <BattleState.hpp>
#include <RulesetRandom.hpp>
#include <StatusAuras.hpp>
#include <StatusBuffs.hpp>
#include <StatusMarks.hpp>

#include <cstdint>
#include <span>

namespace dwe::game::battle {

// What the original shows over the fighters (battle_effect.c): their statuses (StatusMarks), the
// finisher's aura and the item bursts (StatusAuras), and the stat disk and the cure's rings
// (StatusBuffs). The bubbles and the confusion roll rand() as they start, so with the original's
// rolls (Battle::useOriginalRolls) they draw from the battle's generator, in step with the
// original; otherwise from their own. The world objects' directions are rolled once as the battle
// loads (loadBattleData: BTL_initializeBattleItemParticles, BTL_initializeUnk3, BTL_initializeUnk2,
// BTL_initializeFinisherAuraModel, 184 rand() in all), from the visuals' own rolls.
class StatusVisuals : public StatusMarks, public StatusAuras, public StatusBuffs {
public:
  using Vec3 = StatusVec3;
  using SparkPair = StatusSparkPair;

  explicit StatusVisuals(std::uint64_t seed = 0);

  // One frame of every visual (BTL_battleTickFrame: tickObjects, after the fighters); the
  // trails read where the fighters stand.
  void tick(ruleset::Random& random, std::span<const Fighter> fighters = {});
  // Ends them all (BTL_deinitializeCombat, BTL_removeAll*Effects).
  void clear();

  // The rolls when the battle's are not the original's.
  [[nodiscard]] ruleset::Random& ownRolls() { return ownRolls_; }
  // BUFF_MODEL_FRAME: the frames since the battle loaded, whose parity picks the disk's palette
  // row (buff_model.c: tickBuffModel, morphBuffModel: 491 on even frames, 492 on odd).
  [[nodiscard]] std::int64_t frames() const { return frames_; }

private:
  std::int64_t frames_ = 0;
  ruleset::Random ownRolls_;
};

} // namespace dwe::game::battle
