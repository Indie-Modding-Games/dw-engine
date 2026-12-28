#include <CoreOriginalMath.hpp>
#include <EvolutionEffects.hpp>
#include <FieldEffects.hpp>
#include <HitParticles.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <functional>
#include <utility>
#include <vector>

namespace dwe::app {

namespace {

using core::original::cos512;
using core::original::sin512;

// CLOUD_FX_SPRITE: 32 x 32 texels at v 0x80 of the page (row 0 of the image), its point the
// middle; the GsSPRITE's scale is in 4096ths.
constexpr float FieldCloudSide = 32.0F;
constexpr float ScaleOne = 4096.0F;
// renderSprite sorts at distance >> 4 below 0x1000.
constexpr float SpriteFarDepth = 0x1000 * 16.0F;
// renderParticleFX: PARTICLE_FX_FLASH_COUNT and PARTICLE_FX_PARTICLE_COUNT by `count`.
constexpr std::array<std::int32_t, 3> FlashCounts{2, 3, 2};
constexpr std::array<std::int32_t, 3> ParticleCounts{0x19, 0x30, 0x14};
// The flash shows on the spark's second frame, 0x40 texels of SPOT256 at u 0x40, v 0xC0 of its
// page (row 64 of the image), mirrored into four; its size scales by VIEWPORT_DISTANCE * 8 over
// the depth, in 1024ths of the 63 texels.
constexpr std::int32_t FlashState = 2;
constexpr std::int32_t FieldFlashScaleTimes = 8;
constexpr std::int32_t FlashTexels = 63;
constexpr std::int32_t FlashShift = 10;
constexpr glm::vec2 FieldGlowImageSize{128.0F, 128.0F};
constexpr glm::vec2 FlashTexel{64.0F, 64.0F};
constexpr float FlashSide = 64.0F;
// The particles spread along sin (512 a turn) of 0 to 0x6E over the timer, >> 7.
constexpr std::int32_t SpreadAngle = 0x6E;
constexpr std::int32_t SpreadShift = 7;
constexpr std::int32_t DirectionShift = 9;
constexpr std::int32_t SparkParticleSize = 0x28;
// initializeParticleFX: 50 directions, each (0, 0, (rand() % 150 + 250) * 16) turned by three
// angles of (rand() & 0x7F) - 0x40 in 64ths of a turn, rolled at boot from the same rand() state
// every time: measured in FX_PARTICLE_DATA (the same in a field and a battle savestate).
constexpr std::array<glm::ivec3, 50> ParticleDirections{
    glm::ivec3{-2949, 2585, 2600},  glm::ivec3{-4554, -130, 427},    glm::ivec3{4563, 231, 1041},
    glm::ivec3{1288, -1763, -3765}, glm::ivec3{3516, -3787, -2615},  glm::ivec3{1787, 2150, 4401},
    glm::ivec3{1161, 5837, 0},      glm::ivec3{-1407, 2760, -3730},  glm::ivec3{3753, -767, -1854},
    glm::ivec3{2175, -4952, -1015}, glm::ivec3{-3383, 1101, -4284},  glm::ivec3{576, -4977, -1396},
    glm::ivec3{-442, 5079, -840},   glm::ivec3{-1637, 4064, 1265},   glm::ivec3{-1839, 4833, -1287},
    glm::ivec3{2506, -4714, -201},  glm::ivec3{4195, -137, 456},     glm::ivec3{3333, -4895, 972},
    glm::ivec3{1030, -5236, -1058}, glm::ivec3{-3081, -3516, 856},   glm::ivec3{284, 4658, -2362},
    glm::ivec3{-2530, 2532, -2589}, glm::ivec3{3702, -4534, 442},    glm::ivec3{-60, -2580, 4879},
    glm::ivec3{1810, 2007, 3984},   glm::ivec3{-1134, 3863, 4680},   glm::ivec3{-616, 4301, 4431},
    glm::ivec3{-376, 3612, 1893},   glm::ivec3{1628, 3466, -1854},   glm::ivec3{1092, 3971, 3454},
    glm::ivec3{3046, 1325, 5224},   glm::ivec3{4941, -1267, -418},   glm::ivec3{2064, -2937, 2342},
    glm::ivec3{4342, 2321, 2632},   glm::ivec3{-4432, -1408, 2468},  glm::ivec3{287, -2382, -4542},
    glm::ivec3{2725, -4043, -140},  glm::ivec3{-2716, -2379, -5071}, glm::ivec3{4730, -944, 472},
    glm::ivec3{-336, -1205, -5607}, glm::ivec3{950, 4089, 456},      glm::ivec3{2415, -2469, 4866},
    glm::ivec3{1857, -4066, 1748},  glm::ivec3{-748, -1881, 3706},   glm::ivec3{4096, -3387, -1906},
    glm::ivec3{2411, 436, -4641},   glm::ivec3{-2200, -3127, -1681}, glm::ivec3{4143, 1459, 2007},
    glm::ivec3{3690, -1702, 1258},  glm::ivec3{-4363, 1364, 1357}};

// effect_common.c: renderFXParticle: a 16 x 16 picture at u 0, v 0xA0 of the page (row 32 of the
// image), `size` world units wide, semi-transparent additive and shaded; addFXPrim sorts it 0x37
// ordering-table entries (of 16 units) ahead of its depth, and only between entries 0x20 and
// 0x1000.
constexpr glm::vec2 EffectImageSize{256.0F, 48.0F};
constexpr glm::vec2 ParticleTexel{0.0F, 32.0F};
constexpr float ParticleTexels = 15.0F;
constexpr std::int32_t PrimPull = 0x37;
constexpr std::int32_t DepthUnit = 16;
constexpr std::int32_t OrderMin = 0x20;
constexpr std::int32_t OrderMax = 0x1000;
constexpr float ShadeOne = 128.0F;

// efe.c: renderEntityParticleFX: ENTITY_PARTICLE_FX_MODES: the world size, the first texels (v
// from the page's 0x80, the image's row 0) and the texels across and down; the picture steps
// (span + 1) across with the timer % 4. Colour 0x80, added.
struct MoteLook {
  float width;
  float height;
  float u;
  float v;
  float spanU;
  float spanV;
};
constexpr float PageRowOfImage = 0x80;
constexpr std::array<MoteLook, 9> MoteLooks{{{0x78, 0x50, 0x80, 0x80, 0x0F, 0x0F},
                                             {0x78, 0x50, 0xC0, 0x80, 0x0F, 0x0F},
                                             {0xC8, 0x50, 0x80, 0x90, 0x1F, 0x07},
                                             {0xC8, 0x96, 0x80, 0x80, 0x0F, 0x0F},
                                             {0xC8, 0x96, 0xC0, 0x80, 0x0F, 0x0F},
                                             {0xFA, 0x64, 0x80, 0x90, 0x1F, 0x07},
                                             {0x64, 0x64, 0x80, 0x80, 0x0F, 0x0F},
                                             {0x64, 0x64, 0xC0, 0x80, 0x0F, 0x0F},
                                             {0xC8, 0x64, 0x80, 0x90, 0x1F, 0x07}}};
constexpr std::int32_t MoteSteps = 4;
constexpr std::int32_t RingParticleSize = 24;
// renderHealingParticles: PARTICLE_COLOR1 and PARTICLE_COLOR2 by the spiral's counter (the second
// at half the size), PARTICLE_COLOR3 by the ring's.
constexpr std::array<glm::ivec3, 18> SpiralColors{
    glm::ivec3{0x02, 0x04, 0x01}, glm::ivec3{0x04, 0x06, 0x02}, glm::ivec3{0x07, 0x09, 0x03},
    glm::ivec3{0x0A, 0x0B, 0x03}, glm::ivec3{0x0C, 0x0D, 0x04}, glm::ivec3{0x0F, 0x10, 0x04},
    glm::ivec3{0x12, 0x12, 0x05}, glm::ivec3{0x15, 0x15, 0x06}, glm::ivec3{0x17, 0x17, 0x06},
    glm::ivec3{0x1A, 0x19, 0x07}, glm::ivec3{0x1D, 0x1C, 0x07}, glm::ivec3{0x1F, 0x1E, 0x08},
    glm::ivec3{0x22, 0x21, 0x09}, glm::ivec3{0x25, 0x23, 0x09}, glm::ivec3{0x27, 0x25, 0x0A},
    glm::ivec3{0x2A, 0x28, 0x0A}, glm::ivec3{0x2D, 0x2A, 0x0B}, glm::ivec3{0x30, 0x2D, 0x0C}};
constexpr std::array<glm::ivec3, 18> SpiralCoreColors{
    glm::ivec3{0x04, 0x09, 0x03}, glm::ivec3{0x0A, 0x0E, 0x05}, glm::ivec3{0x10, 0x13, 0x06},
    glm::ivec3{0x16, 0x18, 0x07}, glm::ivec3{0x1B, 0x1D, 0x09}, glm::ivec3{0x21, 0x23, 0x0A},
    glm::ivec3{0x27, 0x28, 0x0B}, glm::ivec3{0x2D, 0x2D, 0x0D}, glm::ivec3{0x33, 0x32, 0x0E},
    glm::ivec3{0x39, 0x37, 0x0F}, glm::ivec3{0x3F, 0x3D, 0x10}, glm::ivec3{0x44, 0x42, 0x12},
    glm::ivec3{0x4A, 0x47, 0x13}, glm::ivec3{0x50, 0x4C, 0x14}, glm::ivec3{0x56, 0x51, 0x16},
    glm::ivec3{0x5C, 0x57, 0x17}, glm::ivec3{0x62, 0x5C, 0x18}, glm::ivec3{0x68, 0x61, 0x1A}};
constexpr std::array<glm::ivec3, 6> RingColors{
    glm::ivec3{0x47, 0x51, 0x00}, glm::ivec3{0x60, 0x6B, 0x19}, glm::ivec3{0x7D, 0x86, 0x3D},
    glm::ivec3{0xB3, 0xBB, 0x7A}, glm::ivec3{0xD7, 0xDC, 0xB7}, glm::ivec3{0xFF, 0xFF, 0xFF}};

// butterfly.c: renderButterfly: a turn of 150 around the point every 0x3C frames, three turns up
// and down by 50 over them, 100 up; the 16 x 16 picture at v 0xB0 of the page (row 48 of the
// image) flaps between u 0 and 16 every 2 frames, 0x5400 4096ths of it wide, drawn between depths
// 0x200 and 0x10000.
constexpr std::int32_t ButterflyCycle = 0x3C;
constexpr std::int32_t ButterflyTurn = 0x200;
constexpr std::int32_t ButterflyBobTurns = 0x600;
constexpr std::int32_t ButterflyReach = 150;
constexpr std::int32_t ButterflyBob = 50;
constexpr std::int32_t ButterflyLift = 100;
constexpr glm::vec2 ButterflyImageSize{256.0F, 64.0F};
constexpr float ButterflyV = 48.0F;
constexpr float ButterflySide = 16.0F;
constexpr std::int32_t ButterflyScale = 0x5400;
constexpr float ButterflyNear = 0x200;
constexpr float ButterflyFar = 0x10000;
constexpr std::int32_t FixedOne = 4096;

// The world's axes are the original's with y and z the other way.
glm::vec3 worldOf(OriginalPoint p) {
  return {static_cast<float>(p.x), static_cast<float>(-p.y), static_cast<float>(-p.z)};
}

glm::vec4 shadeOf(glm::ivec3 color) {
  return glm::vec4{glm::vec3{color} / ShadeOne, 1.0F};
}

struct Sorted {
  float depth = 0.0F;
  ScenePrim prim;
};

// A picture standing up at a clip point, `half` original pixels to each side, the texels from
// `texel` to `texel + side` of an image of `imageSize`.
ScenePrim upright(glm::vec4 clip, glm::vec2 half, glm::vec2 texel, glm::vec2 side,
                  glm::vec2 imageSize, rhi::TextureId texture, glm::vec4 color) {
  const glm::vec2 from = texel / imageSize;
  const glm::vec2 to = (texel + side) / imageSize;
  ScenePrim prim{.shape = ScenePrim::Shape::Quad,
                 .color = color,
                 .texture = texture,
                 .blend = ScenePrimBlend::Additive,
                 .stpMask = true};
  prim.corners[0] = {.clip = clip, .offset = {-half.x, -half.y}, .uv = from};
  prim.corners[1] = {.clip = clip, .offset = {half.x, -half.y}, .uv = {to.x, from.y}};
  prim.corners[2] = {.clip = clip, .offset = {-half.x, half.y}, .uv = {from.x, to.y}};
  prim.corners[3] = {.clip = clip, .offset = {half.x, half.y}, .uv = to};
  return prim;
}

// effect_common.c: renderFXParticle.
void addParticle(std::vector<Sorted>& out, const FieldEffectView& view, OriginalPoint at,
                 std::int32_t size, glm::ivec3 color) {
  if (!view.images.particles) {
    return;
  }
  const glm::vec3 world = worldOf(at);
  const float depth = view.frame.depth(world);
  const std::int32_t order = (static_cast<std::int32_t>(depth) / DepthUnit) - PrimPull;
  if (depth <= 0.0F || order <= OrderMin || order >= OrderMax) {
    return;
  }
  const float side = static_cast<float>(size) * view.focalLength / depth;
  const glm::vec4 clip = view.frame.clipNearer(world, static_cast<float>(PrimPull * DepthUnit));
  out.push_back(
      {.depth = depth - static_cast<float>(PrimPull * DepthUnit),
       .prim = upright(clip, glm::vec2{side / 2.0F}, ParticleTexel, glm::vec2{ParticleTexels},
                       EffectImageSize, *view.images.particles, shadeOf(color))});
}

// renderCloudFX.
void drawCloud(std::vector<Sorted>& sorted, const FieldEffectView& view, const FieldCloud& cloud) {
  if (!view.images.clouds) {
    return;
  }
  const auto state = static_cast<std::size_t>(cloud.state);
  // Smooth motion: its height, size and shade on the way from the last frame's.
  const auto look = [&cloud,
                     state](const std::array<std::int32_t, game::battle::CloudFxFrames>& table) {
    const auto now = static_cast<float>(table.at(state));
    if (cloud.behind <= 0.0F || state == 0) {
      return now;
    }
    const auto last = static_cast<float>(table.at(state - 1));
    return now + ((last - now) * std::min(cloud.behind, 1.0F));
  };
  const glm::vec3 world{static_cast<float>(cloud.x),
                        -look(game::battle::CloudFxY) * cloud.size -
                            static_cast<float>(cloud.ground),
                        -static_cast<float>(cloud.z)};
  const float depth = view.frame.depth(world);
  if (depth <= 0.0F || depth >= SpriteFarDepth) {
    return;
  }
  const float side = FieldCloudSide * cloud.size * look(game::battle::CloudFxScale) / ScaleOne *
                     view.focalLength / depth;
  const auto u = static_cast<float>(game::battle::CloudFxU.at(state));
  sorted.push_back(
      {.depth = depth,
       .prim =
           upright(view.frame.clip(world), glm::vec2{side / 2.0F}, {u, 0.0F},
                   glm::vec2{FieldCloudSide}, EffectImageSize, *view.images.clouds,
                   glm::vec4{cloud.tint * (look(game::battle::CloudFxShade) / ShadeOne), 1.0F})});
  if (cloud.soft) {
    sorted.back().prim.sampler = rhi::SamplerKind::LinearClamp;
    sorted.back().prim.blend = ScenePrimBlend::Screen;
  }
}

// renderParticleFX: the flash on the spark's second frame, mirrored into four.
void drawFlash(std::vector<Sorted>& sorted, const FieldEffectView& view, const FieldSpark& spark) {
  const auto mode = static_cast<std::size_t>(spark.mode);
  for (std::size_t i = 0; i < static_cast<std::size_t>(FlashCounts.at(mode)); ++i) {
    const glm::vec3 world =
        worldOf(spark.position +
                OriginalPoint{spark.spread[0].at(i), spark.spread[1].at(i), spark.spread[2].at(i)});
    const float depth = view.frame.depth(world);
    const std::int32_t order = static_cast<std::int32_t>(depth) / DepthUnit;
    if (depth <= 0.0F || order <= OrderMin || order >= OrderMax) {
      continue;
    }
    const auto scale = static_cast<std::int64_t>(
        (static_cast<std::int64_t>(spark.spread[3].at(i)) *
         static_cast<std::int64_t>(view.focalLength * FieldFlashScaleTimes)) /
        static_cast<std::int64_t>(depth));
    const std::int64_t reach = (scale * FlashTexels) >> FlashShift;
    if (reach <= 0) {
      continue;
    }
    const SceneGlow glow{.centre = view.frame.clip(world),
                         .half = static_cast<float>(reach + 1),
                         .color = glm::vec3{spark.color} / ShadeOne,
                         .texture = *view.images.glow,
                         .texel = FlashTexel,
                         .side = glm::vec2{FlashSide},
                         .imageSize = FieldGlowImageSize};
    for (const ScenePrim& quarter : glowQuarters(glow)) {
      sorted.push_back({.depth = depth, .prim = quarter});
    }
  }
}

// renderParticleFX.
void drawSpark(std::vector<Sorted>& sorted, const FieldEffectView& view, const FieldSpark& spark) {
  const auto mode = static_cast<std::size_t>(spark.mode);
  if (spark.state == FlashState && view.images.glow) {
    drawFlash(sorted, view, spark);
  }
  if (spark.state >= spark.timer) {
    return;
  }
  const auto colorAt = [&spark](std::int32_t state) {
    return glm::ivec3{originalLerp(spark.color.r, 0, 0, spark.timer, state),
                      originalLerp(spark.color.g, 0, 0, spark.timer, state),
                      originalLerp(spark.color.b, 0, 0, spark.timer, state)};
  };
  const auto spreadAt = [&spark](std::int32_t state) {
    return sin512(originalLerp(0, SpreadAngle, 0, spark.timer, state)) >> SpreadShift;
  };
  if (spark.behind > 0.0F && spark.state > 0) {
    // Smooth motion: the spread and the colour on the way from the last frame's.
    const float behind = std::min(spark.behind, 1.0F);
    const glm::vec3 color =
        glm::mix(glm::vec3{colorAt(spark.state)}, glm::vec3{colorAt(spark.state - 1)}, behind);
    const float spread = glm::mix(static_cast<float>(spreadAt(spark.state)),
                                  static_cast<float>(spreadAt(spark.state - 1)), behind);
    constexpr float DirectionOne = 1 << DirectionShift;
    for (std::size_t i = 0; i < static_cast<std::size_t>(ParticleCounts.at(mode)); ++i) {
      const glm::vec3 offset =
          glm::round(spread * glm::vec3{ParticleDirections.at(i)} / DirectionOne);
      addParticle(sorted, view, spark.position + OriginalPoint{offset}, SparkParticleSize,
                  glm::ivec3{glm::round(color)});
    }
    return;
  }
  const glm::ivec3 color = colorAt(spark.state);
  const std::int32_t spread = spreadAt(spark.state);
  for (std::size_t i = 0; i < static_cast<std::size_t>(ParticleCounts.at(mode)); ++i) {
    const glm::ivec3& direction = ParticleDirections.at(i);
    addParticle(sorted, view,
                spark.position + OriginalPoint{(spread * direction.x) >> DirectionShift,
                                               (spread * direction.y) >> DirectionShift,
                                               (spread * direction.z) >> DirectionShift},
                SparkParticleSize, color);
  }
}

// renderEntityParticleFX: the look's picture at the node, its size in world units (addFXPrim),
// pulled 0x37 ordering-table entries ahead.
void drawMote(std::vector<Sorted>& sorted, const FieldEffectView& view,
              const FieldFighterMote& mote) {
  if (!view.images.fighterParticles || mote.look < 0 ||
      mote.look >= static_cast<std::int32_t>(MoteLooks.size())) {
    return;
  }
  const MoteLook& look = MoteLooks.at(static_cast<std::size_t>(mote.look));
  const float depth = view.frame.depth(mote.position);
  const std::int32_t order = (static_cast<std::int32_t>(depth) / DepthUnit) - PrimPull;
  if (depth <= 0.0F || order <= OrderMin || order >= OrderMax) {
    return;
  }
  const glm::vec2 half = glm::vec2{look.width, look.height} * view.focalLength / depth / 2.0F;
  const float step = static_cast<float>(((mote.timer % MoteSteps) + MoteSteps) % MoteSteps);
  const glm::vec2 texel{look.u + ((look.spanU + 1.0F) * step), look.v - PageRowOfImage};
  const glm::vec4 clip =
      view.frame.clipNearer(mote.position, static_cast<float>(PrimPull * DepthUnit));
  sorted.push_back({.depth = depth - static_cast<float>(PrimPull * DepthUnit),
                    .prim = upright(clip, half, texel, {look.spanU, look.spanV}, EffectImageSize,
                                    *view.images.fighterParticles, glm::vec4{1.0F})});
}

void drawHealing(std::vector<Sorted>& sorted, const FieldEffectView& view,
                 const FieldHealing& healing, float behind) {
  // renderHealingParticles. Smooth motion fades each particle's shade from the last frame's.
  const auto shadeOf = [behind](const auto& colors, std::int32_t counter, std::int32_t lit) {
    const auto now = static_cast<std::size_t>(counter);
    if (behind <= 0.0F || counter + 1 >= lit) {
      return colors.at(now);
    }
    return glm::ivec3{
        glm::round(glm::mix(glm::vec3{colors.at(now)}, glm::vec3{colors.at(now + 1)}, behind))};
  };
  for (const HealingMote& mote : healing.spiral) {
    if (mote.counter < 0) {
      continue;
    }
    addParticle(sorted, view, mote.position, mote.size,
                shadeOf(SpiralColors, mote.counter, SpiralLit));
    addParticle(sorted, view, mote.position, mote.size >> 1,
                shadeOf(SpiralCoreColors, mote.counter, SpiralLit));
  }
  if (healing.ring) {
    for (const HealingMote& mote : healing.rings) {
      if (mote.counter >= 0) {
        addParticle(sorted, view, mote.position, RingParticleSize,
                    shadeOf(RingColors, mote.counter, RingLit));
      }
    }
  }
}

// renderButterfly.
void drawButterfly(std::vector<Sorted>& sorted, const FieldEffectView& view,
                   const FieldButterfly& butterfly, float behind) {
  // renderButterfly.
  const std::int32_t frameNumber = butterfly.frame;
  const auto offsetAt = [](std::int32_t number) {
    std::int32_t angle = originalLerp(0, ButterflyTurn, 0, ButterflyCycle, number);
    const std::int32_t dx = (sin512(angle) * ButterflyReach) / FixedOne;
    const std::int32_t dz = (cos512(angle) * ButterflyReach) / FixedOne;
    angle = originalLerp(0, ButterflyBobTurns, 0, ButterflyCycle, number);
    const std::int32_t dy = ((sin512(angle) * ButterflyBob) / FixedOne) - ButterflyLift;
    return worldOf({dx, dy, dz});
  };
  glm::vec3 offset = offsetAt(frameNumber);
  if (butterfly.moved && behind > 0.0F) {
    offset = glm::mix(offset, offsetAt(frameNumber - 1), behind);
  }
  const glm::vec3 world = *view.butterflyCentre + offset;
  const float depth = view.frame.depth(world);
  if (depth > ButterflyNear && depth < ButterflyFar) {
    const float side =
        ButterflySide * static_cast<float>(ButterflyScale) / ScaleOne * view.focalLength / depth;
    const float u = ((frameNumber >> 1) & 1) != 0 ? ButterflySide : 0.0F;
    sorted.push_back({.depth = depth,
                      .prim = upright(view.frame.clip(world), glm::vec2{side / 2.0F},
                                      {u, ButterflyV}, glm::vec2{ButterflySide}, ButterflyImageSize,
                                      *view.images.butterfly, glm::vec4{1.0F})});
  }
}

} // namespace

std::vector<ScenePrim> FieldEffects::draw(const FieldEffectView& view) const {
  std::vector<Sorted> sorted;
  const float behind = 1.0F - std::clamp(view.progress, 0.0F, 1.0F);
  for (FieldCloud cloud : shown_.clouds) {
    cloud.behind = cloud.state > cloud.born ? behind : 0.0F;
    drawCloud(sorted, view, cloud);
  }
  for (FieldSpark spark : shown_.sparks) {
    spark.behind = spark.state > spark.born ? behind : 0.0F;
    drawSpark(sorted, view, spark);
  }
  if (view.battle != nullptr) {
    for (const FieldCloud& cloud : view.battle->clouds) {
      drawCloud(sorted, view, cloud);
    }
    for (const FieldSpark& spark : view.battle->sparks) {
      drawSpark(sorted, view, spark);
    }
    for (const FieldFighterMote& mote : view.battle->motes) {
      drawMote(sorted, view, mote);
    }
  }
  for (const FieldGlow& glow : shown_.glows) {
    addParticle(sorted, view, glow.position, glow.size, glow.color);
  }
  if (shown_.healing) {
    drawHealing(sorted, view, *shown_.healing, behind);
  }
  if (shown_.butterfly && view.butterflyCentre && view.images.butterfly) {
    drawButterfly(sorted, view, *shown_.butterfly, behind);
  }
  // The ordering table: far first.
  std::ranges::stable_sort(sorted, std::ranges::greater{}, &Sorted::depth);
  std::vector<ScenePrim> out;
  out.reserve(sorted.size());
  for (Sorted& entry : sorted) {
    out.push_back(std::move(entry.prim));
  }
  return out;
}

} // namespace dwe::app
