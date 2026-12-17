#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

#include "mechanics/effects/EffectOps.hpp"
#include "mechanics/effects/effect_math.hpp"

// The sub-ops that read the fighters; the arguments come in push order.
namespace dwe::game::battle {

namespace {

namespace fx = effect_math;

using assets::EffectWidth;

EffectVector sizeOf(const EffectOp& op, std::optional<FighterId> fighter) {
  const std::optional<EffectBody> body = op.engine.fighters.body(fighter);
  return body ? EffectVector{.x = body->radius, .y = body->height, .z = body->radius}
              : EffectVector{};
}

// BTL_getSourceBoneTransform, BTL_getTargetBoneTransform: a node's point and its YXZ angles.
void boneTransform(const EffectOp& op, const EffectArgs& args, std::optional<FighterId> fighter) {
  const EffectMatrix m = op.engine.fighters.node(fighter, args[0]).value_or(EffectMatrix{});
  op.slot.setVector(args[1], m.t);
  op.slot.setVector(args[2], fx::toShort(fx::eulerYXZ(m)));
}

// BTL_checkTechCompatibility: the entry of the source's original type; without one the effect ends
// (EFE_ACTIVE_SECTION -1). Without a body the first entry stands in.
void checkTechCompatibility(const EffectOp& op, const EffectArgs& args) {
  const auto found = op.slot.script.boneOffsets.find(static_cast<std::uint32_t>(args[0]));
  if (found == op.slot.script.boneOffsets.end() || found->second.empty()) {
    return;
  }
  const std::vector<assets::EffectBoneOffset>& entries = found->second;
  EffectSubEffect& self = op.self();
  const std::optional<EffectBody> body = op.engine.fighters.body(self.source);
  if (!body) {
    self.boneOffset = entries.front();
    return;
  }
  const auto entry = std::ranges::find(entries, body->species, &assets::EffectBoneOffset::species);
  if (entry == entries.end()) {
    // The port also frees the instance the start spawned, which nothing would run or free.
    op.registers().activeSection.reset();
    op.slot.setFrame(op.registers().current, FreeFrame);
    op.abort();
    return;
  }
  self.boneOffset = *entry;
}

// A fighter the target picks may take: standing, and not the source unless allowed.
bool effectEligible(const EffectOp& op, FighterId fighter, bool allowSelf) {
  const std::optional<EffectBody> body = op.engine.fighters.body(fighter);
  return body && body->standing && (allowSelf || op.self().source != fighter);
}

// battle_effect.c: BTL_selectNextTargetEntity: the next standing fighter but the source (its entity
// index, -1 after the last).
void selectNextTarget(const EffectOp& op, const EffectArgs& args) {
  const std::vector<FighterId> fighters = op.engine.fighters.all();
  std::size_t& cursor = op.registers().targetCursor;
  while (cursor < fighters.size() && !effectEligible(op, fighters[cursor], false)) {
    ++cursor;
  }
  if (cursor >= fighters.size()) {
    op.slot.write(args[0], EffectWidth::Int32, -1);
    return;
  }
  op.self().target = fighters[cursor];
  op.slot.write(args[0], EffectWidth::Int32, static_cast<std::int32_t>(cursor + 1));
  ++cursor;
}

// battle_effect.c: BTL_selectRandomTargetEntity: one a few further on, the source too when allowed.
void selectRandomTarget(const EffectOp& op, const EffectArgs& args) {
  constexpr std::uint32_t Skips = 8;
  const std::vector<FighterId> fighters = op.engine.fighters.all();
  std::size_t& cursor = op.registers().targetCursor;
  // Assumption: the flight probe asks when the effect reaches another fighter, and the battle
  // never lets a technique hit its own user, so its random pick passes over the source (Nightmare
  // Syndromer's bats may fly back to their user in the original; there they hit nobody here).
  const bool allowSelf = args[0] != 0 && !op.engine.probe.on;
  if (std::ranges::none_of(fighters,
                           [&](FighterId f) { return effectEligible(op, f, allowSelf); })) {
    return;
  }
  for (std::uint32_t n = op.engine.rolls.draw() % Skips + 1; n > 0;) {
    cursor = (cursor + 1) % fighters.size();
    if (effectEligible(op, fighters[cursor], allowSelf)) {
      --n;
    }
  }
  op.self().target = fighters[cursor];
}

// BTL_faceTargetEntity turns the attacker to its target: the battle does it (targetFacings).
void faceTarget(const EffectOp& op, const EffectArgs& /*args*/) {
  if (op.self().target) {
    ++op.engine.probe.facings;
  }
}

// BTL_addSourceEntityParticleFX: `timer` frames of a particle on a node of the attacker
// (addEntityParticleFX).
void addSourceParticles(const EffectOp& op, const EffectArgs& args) {
  HitParticles* particles = op.engine.particles;
  const std::optional<FighterId> source = op.self().source;
  if (particles != nullptr && source && !args.empty()) {
    ruleset::Random* rolls = op.engine.rolls.battle();
    particles->attach(rolls != nullptr ? *rolls : particles->ownRolls(), *source, args[0]);
  }
}

constexpr auto FighterOps = std::to_array<EffectOpEntry>({
    {.name = "check_tech_compatibility", .run = checkTechCompatibility},
    // BTL_copyTargetEntityPosition: the target's node 0.
    {.name = "get_target_position",
     .run =
         [](const EffectOp& op, const EffectArgs& args) {
           op.slot.setVector(
               args[0], op.engine.fighters.node(op.self().target, 0).value_or(EffectMatrix{}).t);
         }},
    {.name = "get_source_size",
     .run =
         [](const EffectOp& op, const EffectArgs& args) {
           op.slot.setVector(args[0], sizeOf(op, op.self().source));
         }},
    {.name = "get_target_size",
     .run =
         [](const EffectOp& op, const EffectArgs& args) {
           op.slot.setVector(args[0], sizeOf(op, op.self().target));
         }},
    {.name = "get_source_bone_transform",
     .run = [](const EffectOp& op,
               const EffectArgs& args) { boneTransform(op, args, op.self().source); }},
    {.name = "get_target_bone_transform",
     .run = [](const EffectOp& op,
               const EffectArgs& args) { boneTransform(op, args, op.self().target); }},
    {.name = "select_next_target", .run = selectNextTarget},
    {.name = "select_random_target", .run = selectRandomTarget},
    {.name = "face_target", .run = faceTarget},
    {.name = "add_source_particles", .run = addSourceParticles},
    // BTL_setTargetToHitEntity makes the hit fighter the target, which is the battle's target.
    {.name = "target_hit_entity", .run = [](const EffectOp& /*op*/, const EffectArgs& /*args*/) {}},
});

} // namespace

bool fighterOp(const EffectOp& op, std::string_view name, const EffectArgs& args) {
  return runEffectOp(FighterOps, op, name, args);
}

} // namespace dwe::game::battle
