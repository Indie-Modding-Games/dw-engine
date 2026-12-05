#include "mechanics/effects/EffectFx.hpp"

#include <CoreLog.hpp>
#include <HitParticles.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "mechanics/effects/EffectOp.hpp"
#include "mechanics/effects/effect_math.hpp"

namespace dwe::game::battle {

namespace {

namespace fx = effect_math;

using assets::EffectWidth;

constexpr std::int32_t ByteMask = 0xFF;
// BTL_addParticleEmitter: the start offset is the strength * 16, the speed strength / 8 * 16 and
// the slowing strength / 160 * 16.
constexpr std::int32_t EmitterOffsetScale = 16;
constexpr std::int32_t EmitterSpeedDivisor = 8;
constexpr std::int32_t EmitterSlowingDivisor = 160;
// BTL_tickParticleEmitters: a new particle's turn on each axis, ((rand() & 0x7f) - 0x40) << 12
// / 64.
constexpr std::uint32_t TurnRollMask = 0x7F;
constexpr std::int32_t TurnRollMiddle = 0x40;
constexpr std::int32_t TurnRollScale = 64;
// The particles an emitter moves; one more stays empty and ends the search for a free one.
constexpr std::size_t EmitterParticles = 20;
// BTL_renderParticleEmitters: the ends of a particle, as sixteenths of the way from its start
// point (<< 4 over the start offset, the direction then >> 8).
constexpr std::int32_t StreakNear = 4;
constexpr std::int32_t StreakFar = 2;
constexpr std::int32_t StreakTail = 7;
constexpr std::int32_t StreakTrail = 5;
constexpr std::int32_t DirectionShift = 8;

// efe.c: EFECreateFlash takes these modes (a negative one places the flash on the screen; the
// scripts use none).
constexpr std::int32_t FlashAdd = 0;
constexpr std::int32_t FlashAddOther = 1;
constexpr std::int32_t FlashSubtract = 0x20;
// renderEFEFlash: the light sheet's quarter by mode (MAIN_D_8013421C[mode & 3]).
constexpr std::array<std::int32_t, 4> FlashU = {0x40, 0x00, 0x00, 0x00};
constexpr std::int32_t FlashModeMask = 3;
// The fade: _sin of 0x80 (a quarter of _sin's turn, full) down to 0x14 over the flash.
constexpr std::int32_t FlashFadeStart = 0x80;
constexpr std::int32_t FlashFadeEnd = 0x14;
// The swell over the first 0x17 frames: _sin up to 0x1eb, times 300 / 4096, plus 1.
constexpr std::int32_t FlashSwellAngle = 0x1EB;
constexpr std::int32_t FlashSwellFrames = 0x17;
constexpr std::int32_t FlashSwellSize = 300;

constexpr std::int32_t FixedShift = 12;

std::int16_t short16(std::int32_t value) {
  return static_cast<std::int16_t>(fx::toShort(value));
}

EffectVector bytes(const EffectVector& v) {
  return {.x = v.x & ByteMask, .y = v.y & ByteMask, .z = v.z & ByteMask};
}

// BTL_renderParticleEmitters: the near and far ends of a particle by the emitter's kind, as
// sixteenths of the way from its start point; nothing for another kind (the original leaves both
// ends unset for one; no script uses one).
std::optional<std::pair<std::int32_t, std::int32_t>>
streakEnds(std::int8_t kind, std::int32_t distance, std::int32_t gone) {
  switch (kind) {
  case 0:
    return std::pair{distance << StreakNear, (distance + StreakTail) << StreakNear};
  case 1:
    return std::pair{distance << StreakNear, distance << StreakFar};
  case 2:
    return std::pair{gone << StreakNear, (gone - StreakTrail) << StreakNear};
  case 3:
    return std::pair{gone << StreakNear, gone << StreakFar};
  default:
    return std::nullopt;
  }
}

} // namespace

bool EffectFx::add(const EffectOp& op, std::string_view name,
                   const std::vector<std::int32_t>& args) {
  if (name == "add_particle_emitter") {
    addEmitter(op, args);
  } else if (name == "add_cloud") {
    addCloud(op, args);
  } else if (name == "create_flash") {
    addFlash(op, args);
  } else {
    return false;
  }
  return true;
}

// battle_effect.c: BTL_addParticleEmitter: kind, strength, colour, frames; on the running
// instance, in the first of the 4 free emitters.
void EffectFx::addEmitter(const EffectOp& op, const std::vector<std::int32_t>& args) {
  const std::optional<std::uint32_t> current = op.registers().current;
  if (args.size() < 4 || !current) {
    return;
  }
  const auto free = std::ranges::find_if(
      emitters_, [](const std::optional<Emitter>& emitter) { return !emitter.has_value(); });
  if (free == emitters_.end()) {
    return;
  }
  const std::int32_t strength = args[1];
  Emitter emitter;
  emitter.slot = op.index;
  emitter.instance = *current;
  emitter.kind = static_cast<std::int8_t>(args[0]);
  emitter.color = bytes(op.slot.vectorAt(args[2]));
  emitter.frames = short16(args[3]);
  emitter.startOffset = short16(strength * EmitterOffsetScale);
  emitter.startVelocity = short16(strength / EmitterSpeedDivisor * EmitterOffsetScale);
  emitter.acceleration = short16(strength / EmitterSlowingDivisor * EmitterOffsetScale);
  *free = emitter;
  core::logDebug("[port:battle] BTL_addParticleEmitter (battle_effect.c:4288): slot {} kind {} "
                 "strength {} colour ({}, {}, {}) for {} frames",
                 op.index, emitter.kind, strength, emitter.color.x, emitter.color.y,
                 emitter.color.z, emitter.frames);
}

// battle_effect.c: BTL_addCloudEffect; efe.c: createCloudFX: in the first of 60 free clouds, at
// the point's ground x and z.
void EffectFx::addCloud(const EffectOp& op, const std::vector<std::int32_t>& args) {
  if (args.empty()) {
    return;
  }
  const auto free = std::ranges::find_if(
      clouds_, [](const std::optional<Cloud>& cloud) { return !cloud.has_value(); });
  if (free == clouds_.end()) {
    return;
  }
  const EffectVector at = fx::toShort(op.slot.vectorAt(args[0]));
  *free = Cloud{.slot = op.index, .state = 0, .x = at.x, .z = at.z};
  core::logDebug("[port:battle] createCloudFX (efe.c:714): slot {} at ({}, {})", op.index, at.x,
                 at.z);
}

// efe.c: EFECreateFlash: mode, point, fixed depth, frames, size from and to, colour from and to;
// in the first of 12 free flashes, only for the modes it knows.
void EffectFx::addFlash(const EffectOp& op, const std::vector<std::int32_t>& args) {
  if (args.size() < 8) {
    return;
  }
  const std::int32_t mode = args[0] < 0 ? -args[0] : args[0];
  const auto free = std::ranges::find_if(
      flashes_, [](const std::optional<Flash>& flash) { return !flash.has_value(); });
  if (free == flashes_.end() ||
      (mode != FlashAdd && mode != FlashAddOther && mode != FlashSubtract)) {
    return;
  }
  const auto color = [&](std::int32_t address) {
    const EffectVector c = op.slot.vectorAt(address);
    return EffectVector{.x = short16(c.x), .y = short16(c.y), .z = short16(c.z)};
  };
  *free = Flash{.slot = op.index,
                .position = fx::toShort(op.slot.vectorAt(args[1])),
                .progress = 0,
                .frames = short16(args[3]),
                .mode = short16(args[0]),
                .fixedDepth = short16(args[2]),
                .colorStart = color(args[6]),
                .colorEnd = color(args[7]),
                .sizeStart = args[4],
                .sizeEnd = args[5]};
  core::logDebug("[port:battle] EFECreateFlash (efe.c:808): slot {} mode {} for {} frames, size "
                 "{} to {}",
                 op.index, free->value().mode, free->value().frames, args[4], args[5]);
}

void EffectFx::tick(std::span<const EffectSlot> slots, EffectRolls& rolls) {
  for (std::optional<Emitter>& emitter : emitters_) {
    if (emitter) {
      tickEmitter(emitter, slots, rolls);
    }
  }
  // efe.c: tickCloudFX and tickEFEFlash, as world objects after the effect engine's: a frame
  // more, and the end on the last.
  for (std::optional<Cloud>& cloud : clouds_) {
    if (cloud && ++cloud->state >= CloudFxFrames) {
      cloud.reset();
    }
  }
  for (std::optional<Flash>& flash : flashes_) {
    if (flash && ++flash->progress >= flash->frames) {
      flash.reset();
    }
  }
}

// battle_effect.c: BTL_tickParticleEmitters: an emitter whose instance ended stops; otherwise it
// sends a particle from the instance's point in a random direction (three draws of the game's
// rand()), then every particle closes in, slowing, and the emitter counts down its frames.
void EffectFx::tickEmitter(std::optional<Emitter>& emitter, std::span<const EffectSlot> slots,
                           EffectRolls& rolls) {
  const EffectSlot& owner = slots[emitter->slot];
  if (owner.frameOf(emitter->instance) == FreeFrame) {
    emitter.reset();
    return;
  }
  std::size_t k = 0;
  while (k < EmitterParticles && emitter->particles[k].distance > 0) {
    ++k;
  }
  if (k != EmitterParticles) {
    Particle& particle = emitter->particles[k];
    particle.distance = emitter->startOffset;
    particle.velocity = emitter->startVelocity;
    EffectVector turn;
    for (std::int32_t* axis : {&turn.x, &turn.y, &turn.z}) {
      const auto roll = static_cast<std::int32_t>(rolls.draw() & TurnRollMask);
      *axis = ((roll - TurnRollMiddle) << FixedShift) / TurnRollScale;
    }
    particle.direction = fx::toShort(
        fx::apply(fx::rotZYX(turn), EffectVector{.x = 0, .y = 0, .z = emitter->startOffset}));
    particle.position = fx::toShort(
        owner.vectorAt(static_cast<std::int32_t>(emitter->instance) + InstancePosition));
  }
  for (std::size_t p = 0; p < EmitterParticles; ++p) {
    Particle& particle = emitter->particles[p];
    if (particle.distance > 0) {
      particle.distance = short16(particle.distance - particle.velocity);
      particle.velocity = short16(particle.velocity - emitter->acceleration);
    }
  }
  emitter->frames = short16(emitter->frames - 1);
  if (emitter->frames <= 0) {
    emitter.reset();
  }
}

void EffectFx::render(std::vector<EffectDraw>& draws) const {
  // efe.c: renderCloudFX: the frame's height, sheet frame, shade and size.
  for (const std::optional<Cloud>& cloud : clouds_) {
    if (!cloud) {
      continue;
    }
    const auto state = static_cast<std::size_t>(cloud->state);
    draws.push_back(
        {.slot = cloud->slot,
         .shape = EffectCloud{.position = {.x = cloud->x, .y = CloudFxY.at(state), .z = cloud->z},
                              .u = CloudFxU.at(state),
                              .shade = CloudFxShade.at(state),
                              .scale = CloudFxScale.at(state)}});
  }
  for (const std::optional<Flash>& flash : flashes_) {
    if (flash) {
      draws.push_back({.slot = flash->slot, .shape = flashShape(*flash)});
    }
  }
  // battle_effect.c: BTL_renderParticleEmitters.
  for (const std::optional<Emitter>& emitter : emitters_) {
    if (emitter && emitter->startOffset != 0) {
      renderEmitter(*emitter, draws);
    }
  }
}

// efe.c: renderEFEFlash: the colour fades with _sin, the size goes from one to the other and
// swells over its first frames.
EffectFlash EffectFx::flashShape(const Flash& flash) {
  const std::int32_t t = flash.progress;
  const std::int32_t fade = fx::sin512(fx::lerp(FlashFadeStart, FlashFadeEnd, 0, flash.frames, t));
  const auto channel = [&](std::int32_t from, std::int32_t to) {
    return ((fx::lerp(from, to, 0, flash.frames, t) * fade) >> FixedShift) & ByteMask;
  };
  const std::int32_t mode = flash.mode < 0 ? -flash.mode : flash.mode;
  return EffectFlash{.position = flash.position,
                     .color = {.x = channel(flash.colorStart.x, flash.colorEnd.x),
                               .y = channel(flash.colorStart.y, flash.colorEnd.y),
                               .z = channel(flash.colorStart.z, flash.colorEnd.z)},
                     .size = fx::lerp(flash.sizeStart, flash.sizeEnd, 0, flash.frames, t),
                     .bump = ((fx::sin512(fx::lerp(0, FlashSwellAngle, 0, FlashSwellFrames, t)) *
                               FlashSwellSize) >>
                              FixedShift) +
                             1,
                     .u = FlashU.at(static_cast<std::size_t>(mode & FlashModeMask)),
                     .blend = mode == FlashSubtract ? EffectBlend::Subtract : EffectBlend::Add,
                     .fixedDepth = flash.fixedDepth};
}

void EffectFx::renderEmitter(const Emitter& emitter, std::vector<EffectDraw>& draws) {
  for (std::size_t p = 0; p < EmitterParticles; ++p) {
    const Particle& particle = emitter.particles[p];
    if (particle.distance <= 0) {
      continue;
    }
    const auto ends =
        streakEnds(emitter.kind, particle.distance, emitter.startOffset - particle.distance);
    if (!ends) {
      continue;
    }
    const std::int32_t near = ends->first / emitter.startOffset;
    const std::int32_t far = ends->second / emitter.startOffset;
    const auto along = [&](std::int32_t f) {
      return fx::toShort(
          EffectVector{.x = particle.position.x + ((particle.direction.x * f) >> DirectionShift),
                       .y = particle.position.y + ((particle.direction.y * f) >> DirectionShift),
                       .z = particle.position.z + ((particle.direction.z * f) >> DirectionShift)});
    };
    draws.push_back({.slot = emitter.slot,
                     .shape = EffectStreak{.from = along(near),
                                           .to = along(far),
                                           .color = emitter.color,
                                           .glows = (emitter.kind & 1) == 0}});
  }
}

} // namespace dwe::game::battle
