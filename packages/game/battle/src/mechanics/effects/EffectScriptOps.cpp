#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

#include "mechanics/effects/EffectOps.hpp"

namespace dwe::game::battle {

namespace {

using assets::EffectWidth;

// The sub-ops whose effect the runner keeps: sounds, sub-effect scripts, random numbers and the hit
// checks, which branches read.
constexpr std::string_view PlaySound = "play_sound";
constexpr std::string_view SetSubEffectScripts = "set_sub_effect_scripts";
constexpr std::string_view RandomInRange = "random_in_range";
constexpr std::string_view IsTargetUnhit = "is_target_unhit";
constexpr std::string_view HitTarget = "hit_target";
constexpr std::string_view CheckTargetCollision = "check_target_collision";
// The hit checks that register a hit, and where their `hit` argument is.
constexpr std::array<std::string_view, 4> RegisteringHits = {"check_collision", "apply_box_hit",
                                                             "apply_radius_hit", "apply_line_hit"};
constexpr std::size_t RegisteringHitArg = 1;
constexpr std::size_t TargetCollisionHitArg = 2;

// A hit check answers 1 once the battle hit with the slot's attack; a registering check takes the
// hit, as the original's isHit flag does.
void writeHit(EffectSlot& slot, std::int32_t address, bool consume) {
  const bool hit = slot.hitPending;
  if (consume && hit) {
    slot.hitPending = false;
    slot.hitSinceStart = true;
  }
  slot.write(address, EffectWidth::Int32, hit ? 1 : 0);
}

// battle_effect.c: BTL_addAttackObjectToTarget marks the target hit; the damage stays with the
// battle, which already lands the move's hit.
void hitTarget(const EffectOp& op) {
  const std::optional<FighterId> target = op.self().target;
  if (!target || std::ranges::contains(op.slot.hitTargets, *target)) {
    return;
  }
  op.slot.hitTargets.push_back(*target);
  if (op.engine.probe.on) {
    // The hit is registered at the instance.
    op.engine.probe.touched.push_back({.fighter = *target,
                                       .at = op.instancePosition(),
                                       .onBody = false,
                                       .committed = op.self().detached});
  }
}

} // namespace

void scriptOp(const EffectOp& op, std::string_view name, const EffectArgs& args) {
  EffectSlot& slot = op.slot;
  if (name == PlaySound && !args.empty()) {
    // battle_effect.c: BTL_playEFESound.
    op.engine.sounds.play(op.registers().slot, op.registers().subEffect, args[0]);
  } else if (name == SetSubEffectScripts && args.size() == 2) {
    // battle_effect.c: BTL_initializeSubEffectInstructions.
    slot.setFrame(op.registers().current, 0);
    EffectSubEffect& subEffect = op.self();
    subEffect.tick = static_cast<std::uint32_t>(args[0]);
    subEffect.render = static_cast<std::uint32_t>(args[1]);
  } else if (name == RandomInRange && args.size() == 3) {
    slot.write(args[0], EffectWidth::Int32, op.engine.rolls.inRange(args[1], args[2]));
  } else if (name == IsTargetUnhit && !args.empty()) {
    // battle_effect.c: BTL_isTargetUnhit reads the target's isHit, which hit_target sets.
    const std::optional<FighterId> target = op.self().target;
    const bool marked = target && std::ranges::contains(slot.hitTargets, *target);
    slot.write(args[0], EffectWidth::Int32, slot.hitSinceStart || marked ? 0 : 1);
  } else if (name == HitTarget) {
    hitTarget(op);
  } else if (name == CheckTargetCollision && args.size() > TargetCollisionHitArg) {
    writeHit(slot, args[TargetCollisionHitArg], false);
  } else if (std::ranges::contains(RegisteringHits, name) && args.size() > RegisteringHitArg) {
    writeHit(slot, args[RegisteringHitArg], true);
  }
}

} // namespace dwe::game::battle
