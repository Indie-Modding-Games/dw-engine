#pragma once

#include <BattleState.hpp>
#include <EffectGeometry.hpp>
#include <SpeciesEffects.hpp>

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::game::battle {

// What an effect knows of a fighter (its Entity and species data), in the console's axes.
struct EffectBody {
  // The species table's id of its original type (effect_common.c: getOriginalType), which the
  // bone-offset lists name.
  std::string species;
  // posData->location and rotation.vy (4096 per turn).
  EffectVector location;
  std::int32_t rotationY = 0;
  // The species data's radius and height.
  std::int32_t radius = 0;
  std::int32_t height = 0;
  // Whether it can still be picked (currentHP > 0, on the map).
  bool standing = true;
  // The joints of its model.
  std::int32_t joints = 0;
  // Where the effects that do not name it start, for a species a pack adds; null for a base one,
  // whose effect ends there as the original's.
  const assets::SpeciesEffects* effects = nullptr;
};

// A node of a fighter's model as the original poses it (PositionData), relative to its parent, in
// the console's axes: RotMatrix angles (4096 per turn), location, and scale (4096 for 1).
struct BonePose {
  EffectVector rotation;
  EffectVector location;
  EffectVector scale{.x = 4096, .y = 4096, .z = 4096};

  bool operator==(const BonePose&) const = default;
};

// effect_common.c: calculateBoneMatrix: the matrix of the last node of `chain` (the nodes from the
// model's root down to it, each relative to the one before) for a fighter standing at `place`. The
// root takes the place's facing and location, then each node is multiplied in (vecmath.c:
// calculatePosition, GsMulCoord3) in the console's 4.12 fixed point, which drops the fraction of
// every product: a node a few joints down lands up to three units from where exact maths puts it.
[[nodiscard]] EffectMatrix boneMatrix(const EffectBody& place, std::span<const BonePose> chain);

// Where the effects read the fighters: the battle's places and the models' nodes, which the app
// animates.
class EffectBodies {
public:
  EffectBodies() = default;
  EffectBodies(const EffectBodies&) = delete;
  EffectBodies& operator=(const EffectBodies&) = delete;
  EffectBodies(EffectBodies&&) = delete;
  EffectBodies& operator=(EffectBodies&&) = delete;
  virtual ~EffectBodies() = default;

  [[nodiscard]] virtual std::optional<EffectBody> body(FighterId fighter) const = 0;
  // A node of the fighter's model in the world (effect_common.c: calculateBoneMatrix; the node's
  // posMatrix.workm), the model's node 0 for one it lacks; nothing when the fighter is not drawn.
  [[nodiscard]] virtual std::optional<EffectMatrix> node(FighterId fighter,
                                                         std::int32_t index) const = 0;
  // The radius of a species of the table, which need not fight.
  [[nodiscard]] virtual std::optional<std::int32_t> radiusOf(std::string_view /*species*/) const {
    return std::nullopt;
  }
  // The battle's fighters in the original's entity order (ENTITY_TABLE 1 to 9).
  [[nodiscard]] virtual std::vector<FighterId> fighters() const = 0;
  // Where a point of the original's world stands on the battle's ground (the way back from
  // body()'s location).
  [[nodiscard]] virtual Point ground(const EffectVector& at) const = 0;
};

// A fighter a hit check touched and the point of the hit, the attack object's position
// (graphics.c: addAttackObject), in the console's axes: the instance's for a box check or
// hit_target, the fighter's body toward the source for a radius or line check (onBody). A hit on
// the attacker stops only the sub-effect its start returned (battle_main.c: BTL_removeMoveEffect,
// battle_effect.c: BTL_stopEFESubEffect); a touch made by any other sub-effect is committed from
// the tick its line left that one (committed), and still lands after the attacker is hit.
struct EffectTouch {
  FighterId fighter = 0;
  EffectVector at;
  bool onBody = false;
  std::optional<std::int32_t> committed;

  bool operator==(const EffectTouch&) const = default;
};

} // namespace dwe::game::battle
