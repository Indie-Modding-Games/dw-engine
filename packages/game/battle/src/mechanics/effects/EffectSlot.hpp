#pragma once

#include <BattleState.hpp>
#include <EffectGeometry.hpp>
#include <EffectScript.hpp>
#include <EffectShapes.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace dwe::game::battle {

// EfeInstance: the frame (-1 for a free instance), then the transform's position and rotation.
inline constexpr std::int32_t FreeFrame = -1;
inline constexpr std::int32_t InstancePosition = 4;
inline constexpr std::int32_t InstanceRotation = 0x10;

// A sub-effect of a slot (battle_effect.c: EfeSubEffect): the script it runs each frame and the
// instance it runs on, as offsets into the slot.
struct EffectSubEffect {
  std::optional<std::uint32_t> tick;
  std::optional<std::uint32_t> render;
  std::optional<std::uint32_t> instance;
  std::optional<std::uint32_t> parent;
  // EfeSubEffect sourceEntity, targetEntity and boneOffset.
  std::optional<FighterId> source;
  std::optional<FighterId> target;
  std::optional<assets::EffectBoneOffset> boneOffset;
  // The slot's tick from which a hit on the attacker no longer ends it (EffectTouch::committed).
  std::optional<std::int32_t> detached;
};

// An object's UV animation (battle_effect.c: EfeUvAnim): its keyframes' offset, the keyframe and
// its frame, the frame of the whole loop, and how far it moved the object's texels.
struct EffectUvAnim {
  std::optional<std::uint32_t> keyframes;
  std::int32_t count = 0;
  std::int32_t keyframe = 0;
  std::int32_t keyframeFrame = 0;
  std::int32_t frame = 0;
  std::int32_t loopFrames = 0;
  std::int32_t u = 0;
  std::int32_t v = 0;
};

// A loaded effect: its script, its own copy of the data the scripts read and write (the
// instances, their transforms and the scripts' variables, at the offsets the scripts name) and
// what its sub-effects keep.
struct EffectSlot {
  assets::EffectScript script;
  std::vector<std::byte> data;
  std::vector<EffectSubEffect> subEffects;
  std::vector<EffectUvAnim> uvAnims;
  std::vector<std::optional<EffectVector>> objectColors;
  bool hitPending = false;
  bool hitSinceStart = false;
  // The fighters hit_target marked since the start (the targets' isHit flags).
  std::vector<FighterId> hitTargets;
  // Its init script failed (EFE_ACTIVE_SECTION -2): it never starts.
  bool failed = false;
  // The ticks since its start (-1 during the start) and the sub-effect a hit on the attacker
  // stops (BTL_startEFE's answer, the attacker's efeSubEffect).
  std::int32_t tick = -1;
  std::optional<std::size_t> started;
  EffectPalettes palettes;

  // The data at `address`, widened with its sign; 0 outside the data.
  [[nodiscard]] std::int32_t read(std::int32_t address, assets::EffectWidth width) const;
  // Keeps the value's low bytes; nothing outside the data.
  void write(std::int32_t address, assets::EffectWidth width, std::int32_t value);
  // An EfeVector of three 32-bit values.
  [[nodiscard]] EffectVector vectorAt(std::int32_t address) const;
  void setVector(std::int32_t address, const EffectVector& value);
  // An instance's frame, FreeFrame without one.
  [[nodiscard]] std::int32_t frameOf(std::optional<std::uint32_t> instance) const;
  void setFrame(std::optional<std::uint32_t> instance, std::int32_t frame);
};

} // namespace dwe::game::battle
