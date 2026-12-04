#include "death/death/DeathEffects.hpp"

#include <dwe/core/original_math.hpp>

#include <algorithm>
#include <cstddef>
#include <utility>

#include "death/death/DeathGeometry.hpp"

namespace dwe::app {
namespace {

constexpr std::int32_t FullShare = 16;

// DOOA_tickDissolve phase 0x65 (0xD2 to 0x135): a flash a frame comes down from 100 over the
// partner's head to the ground, half 0 of the glow, 8 frames, scale 0 to 0x14, a grey of 60 plus
// up to 99 a channel fading to 0x14, swaying 10 units to each side along 3 turns of _sin.
constexpr std::int32_t LightFrom = 0xD1;
constexpr std::int32_t LightTo = 0x135;
constexpr std::int32_t LightAbove = 100;
constexpr EvolutionFlash LightFlash{.mode = 0,
                                    .fixedDepth = -1,
                                    .length = 8,
                                    .scaleFrom = 0,
                                    .scaleTo = 0x14,
                                    .colorFrom = glm::ivec3{0},
                                    .colorTo = glm::ivec3{0x14}};
constexpr std::int32_t LightGreyMin = 60;
constexpr std::int32_t LightGreyRoll = 100;
constexpr std::int32_t LightSwayTurns = 0x600;
constexpr std::int32_t LightSway = 10;

// DOOA_tickRebirth: a flash on the egg every frame from 133 to 152.
constexpr std::int32_t HatchFrame = 132;
constexpr std::int32_t SwapFrame = 152;
// The egg's flash: DOOA_FLASH_POSITION (100 over the ground), half 0, 4 frames, scale 0 to
// lerp(20, 10) * 25 * 4096 / 1000, grey lerp(120, 10) plus up to 50/120 of it, fading to a sixth.
constexpr std::int32_t EggFlashAbove = 100;
constexpr std::int32_t EggFlashScaleFrom = 20;
constexpr std::int32_t EggFlashScaleTo = 10;
constexpr std::int32_t EggFlashScaleTimes = 25;
constexpr std::int32_t EggFlashScaleOver = 1000;
constexpr std::int32_t EggFlashGreyFrom = 120;
constexpr std::int32_t EggFlashGreyTo = 10;
constexpr std::int32_t EggFlashGreySpread = 50;
constexpr std::int32_t EggFlashFade = 6;
constexpr std::int32_t EggFlashLength = 4;
constexpr std::size_t MaxFlashes = 12;

void addFlash(DeathFlashList& list, const EvolutionFlash& flash, float offsetX) {
  if (list.flashes.size() < MaxFlashes) {
    list.flashes.push_back(flash);
    list.offsets.push_back(offsetX);
  }
}

void tickFlashes(DeathFlashList& list) {
  for (std::size_t i = list.flashes.size(); i-- > 0;) {
    if (++list.flashes[i].progress >= list.flashes[i].length) {
      list.flashes.erase(list.flashes.begin() + static_cast<std::ptrdiff_t>(i));
      list.offsets.erase(list.offsets.begin() + static_cast<std::ptrdiff_t>(i));
    }
  }
}

// Phase 0x65: the light comes down from over the partner's head.
void addLight(DeathFlashList& list, std::int32_t frame, const DeathShards& shards,
              const DeathPartner& partner, ruleset::Random& random) {
  const glm::ivec3 feet = toOriginalPoint(partner.feet);
  const std::int32_t top =
      shards.anchor().y - (static_cast<std::int32_t>(shards.partnerHeight()) + LightAbove);
  EvolutionFlash flash = LightFlash;
  flash.position =
      toWorldPoint(glm::ivec3{feet.x, originalLerp(top, 0, LightFrom, LightTo, frame), feet.z});
  for (int channel = 0; channel < 3; ++channel) {
    flash.colorFrom[channel] = (deathRoll(random) % LightGreyRoll) + LightGreyMin;
  }
  const std::int32_t sway =
      core::original::sin512(originalLerp(0, LightSwayTurns, LightFrom, LightTo, frame)) *
      LightSway / DeathOne;
  addFlash(list, flash, static_cast<float>(sway));
}

// Phase 0xCE: a flash on the egg every frame.
void addEggFlash(DeathFlashList& list, std::int32_t frame, ruleset::Random& random) {
  EvolutionFlash flash{.position = toWorldPoint(glm::ivec3{0, -EggFlashAbove, 0}),
                       .mode = 0,
                       .fixedDepth = -1,
                       .length = EggFlashLength,
                       .scaleFrom = 0};
  flash.scaleTo = originalLerp(EggFlashScaleFrom, EggFlashScaleTo, HatchFrame, SwapFrame, frame) *
                  EggFlashScaleTimes * DeathOne / EggFlashScaleOver;
  const std::int32_t grey =
      originalLerp(EggFlashGreyFrom, EggFlashGreyTo, HatchFrame, SwapFrame, frame);
  const std::int32_t spread = std::max((grey * EggFlashGreySpread) / EggFlashGreyFrom, 1);
  for (int channel = 0; channel < 3; ++channel) {
    flash.colorFrom[channel] = grey + (deathRoll(random) % spread);
  }
  flash.colorTo = glm::ivec3{grey / EggFlashFade};
  addFlash(list, flash, 0.0F);
}

} // namespace

void DeathEffects::start(std::uint32_t seed) {
  // DOOA_initShardEffect, DOO2_resetShardSets.
  clear();
  random_ = ruleset::Random::original(seed);
}

void DeathEffects::clear() {
  shards_.clear();
  flashes_ = {};
  egg_.clear();
}

void DeathEffects::dissolveStep(std::int32_t frame, const EvolutionBody& body,
                                const DeathPartner& partner) {
  shards_.dissolve(frame, body, partner, random_);
  if (frame > LightFrom && frame <= LightTo) {
    addLight(flashes_, frame, shards_, partner, random_);
  }
}

void DeathEffects::rebirthStep(std::int32_t frame, std::int32_t eggSlot,
                               const std::vector<std::vector<BodyFace>>* egg) {
  egg_.step(frame, eggSlot, egg);
  shards_.rebirth(frame);
  if (frame > HatchFrame && frame <= SwapFrame) {
    addEggFlash(flashes_, frame, random_);
  }
}

void DeathEffects::tickObjects() {
  shards_.tick(random_);
  tickFlashes(flashes_);
  egg_.tick();
}

std::vector<ScenePrim> DeathEffects::draw(const EvolutionBody& body, const DeathView& view) {
  const ScenePrimFrame& frame = view.frame;
  std::vector<SortedPrim> out;

  // model.c: renderWireframed: the whole body while it is not drawn as usual.
  if (shards_.bodyShare() != FullShare) {
    for (std::uint32_t bone = 0; bone < body.boneCount(); ++bone) {
      const std::int32_t grey = WireGreyMin + (deathRoll(random_) % (WireGreyMax - WireGreyMin));
      addWiredFaces(body.boneFaces(bone), {.share = shards_.bodyShare(), .grey = grey, .shade = {}},
                    frame, view.white, out);
    }
  }
  shards_.draw(frame, view.glow, out);

  // renderEFEFlash.
  if (view.glow) {
    const glm::vec3 right = glm::vec3{glm::inverse(frame.view)[0]};
    for (std::size_t i = 0; i < flashes_.flashes.size(); ++i) {
      EvolutionFlash flash = flashes_.flashes[i];
      flash.position += right * flashes_.offsets[i];
      addFlashPrims(flash, frame, view.focalLength, *view.glow, out);
    }
  }

  egg_.drawPieces(frame, view.white, random_, out);
  egg_.drawShards(frame, out);
  if (view.spark) {
    egg_.drawStreaks(frame, *view.spark, random_, out);
  }
  return sortedPrims(std::move(out));
}

} // namespace dwe::app
