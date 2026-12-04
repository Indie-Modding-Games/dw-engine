#include "evolution/scene/EvolutionEffects.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <utility>

namespace dwe::app {
namespace {

// evl.c: EVL_D_80063EFC: from frame 0x70 to 0x9a, a bone breaks on the frames whose entry is not
// negative; from 0x9b to 0x11b one breaks on every frame, until none is left.
constexpr std::int32_t BreakTableFrom = 0x70;
constexpr std::array<std::int8_t, 44> BreakTable{
    0,  -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, 1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, 2,  -1, -1, -1, -1, -1, -1, -1, 3,  -1, -1, -1, 4, -1, 5,  -1, 6,  0};
constexpr std::int32_t BreakEveryFrameFrom = 0x9b;
// The new form shows (EVL_applyEvolution); the rays end and the wireframe starts over.
constexpr std::int32_t SwapFrame = 0x11c;

// EVL_D_80063F28: a square spawns on the frames whose entry (frame % 18) is not 0, its green from
// 0x32 to 0xE6 as the entry goes from 1 to 5, red and blue 0x0A (MAIN_D_801349E8).
constexpr std::array<std::int8_t, 18> RingPattern{1, 2, 3, 4, 5, 4, 3, 2, 1,
                                                  0, 0, 0, 0, 0, 0, 0, 0, 0};
constexpr std::int32_t RingRedBlue = 0x0A;
constexpr std::int32_t RingGreenFrom = 0x32;
constexpr std::int32_t RingGreenTo = 0xE6;
constexpr std::int32_t RingPatternMax = 5;
// EVL_tickParticle and EVL_renderParticle: a square lives 0x56 frames, its half side growing from 8
// to 0x9C4 and its colour fading to black; at most 100 (the table EVL_resetParticles frees).
constexpr std::int32_t RingLife = 0x56;
constexpr std::int32_t RingSizeFrom = 8;
constexpr std::int32_t RingSizeTo = 0x9C4;
constexpr std::size_t MaxRings = 100;

// EVL_brightenDigimonClut from frame 0x70 to 0xCC, at full strength from 0x9A.
constexpr std::int32_t BrightenFrom = 0x70;
constexpr std::int32_t BrightenFull = 0x9A;
constexpr std::int32_t BrightenUntil = 0xCD;
constexpr std::int32_t PercentRoll = 100;

// EVL_tickShardSet and EVL_renderShardSet: a broken bone's faces fly 0x1F frames, moved by their
// normal times the timer over 60, their shade from 130 down to 54 (0x80 is 1); at most 30 sets
// (EVL_initShardSets).
constexpr std::int32_t ShardLife = 0x1F;
constexpr std::int32_t ShardSpeed = 60;
constexpr std::int32_t ShardShadeSpan = 74;
constexpr std::int32_t ShardShadeSteps = 30;
constexpr std::int32_t ShardShadeMin = 54;
constexpr std::size_t MaxShardSets = 30;
// The original's normals are 4096 long.
constexpr float NormalLength = 4096.0F;

// EVL_spawnSpark: at most 16 rays (EVL_resetSparks); EVL_renderSparkStreak: the ray reaches
// length^2 / distance past the middle, length 400 to 500, its tip moved up to 80 each way, grey 10
// to 137, from DEFEFF (palette 1) at (95, 32), (95, 39), (48, 32), added.
constexpr std::size_t MaxSparks = 16;
constexpr std::int32_t SparkLengthFrom = 400;
constexpr std::int32_t SparkLengthTo = 500;
constexpr std::int32_t SparkJitter = 0x50;
constexpr std::int32_t SparkGreyRoll = 128;
constexpr std::int32_t SparkGreyMin = 10;
constexpr glm::vec2 SparkImageSize{256.0F, 48.0F};
constexpr std::array<glm::vec2, 3> SparkTexels{glm::vec2{95.0F, 32.0F}, glm::vec2{95.0F, 39.0F},
                                               glm::vec2{48.0F, 32.0F}};
// The ray goes from the body's middle: bone 1.
constexpr std::uint32_t MiddleBone = 1;

// A breaking bone (evl.c:442): sound 2 to 4 of slot 8 and a flash on the bone: half 1 of the glow,
// sorted by its depth, 10 frames, scale 0 to 0x333, grey 0x96 to 0x14.
constexpr std::int32_t BreakSoundFirst = 2;
constexpr std::int32_t BreakSoundCount = 3;
constexpr EvolutionFlash BreakFlash{.mode = 1,
                                    .fixedDepth = -1,
                                    .length = 0xA,
                                    .scaleFrom = 0,
                                    .scaleTo = 0x333,
                                    .colorFrom = glm::ivec3{0x96},
                                    .colorTo = glm::ivec3{0x14}};
// The flashes over the body (evl.c:507): every other frame from 0xD7 to 0x11B on bone 1, half 0 of
// the glow, in front of everything when (frame & lerp(5, 1)) is 0 and behind it otherwise, scale 0
// to 0x333..0x4800 and grey 0x32..0x78 plus up to 99 a channel, fading to 0x14.
constexpr std::int32_t ClimaxBase = 0xD6;
constexpr std::int32_t ClimaxFrom = 0xD7;
constexpr std::int32_t ClimaxFront = 0x21;
constexpr std::int32_t ClimaxBack = 0xFA0;
constexpr std::int32_t ClimaxMaskFrom = 5;
constexpr std::int32_t ClimaxMaskTo = 1;
constexpr std::int32_t ClimaxScaleFrom = 0x333;
constexpr std::int32_t ClimaxScaleTo = 0x4800;
constexpr std::int32_t ClimaxGreyFrom = 0x32;
constexpr std::int32_t ClimaxGreyTo = 0x78;
constexpr std::int32_t ClimaxGreyEnd = 0x14;
constexpr std::int32_t FlashLength = 0xA;
constexpr std::size_t MaxFlashes = 12;

// The new form fills in from wireframe (PARTNER_WIREFRAME_TOTAL from 0 to 16, 0x126 to 0x14E).
constexpr std::int32_t FillFrom = 0x126;
constexpr std::int32_t FillTo = 0x14E;
constexpr std::int32_t FillUntil = 0x14F;
constexpr std::int32_t FullShare = 16;

// Colours of 0x80 are 1 on a textured primitive; a line's are 0 to 255.
constexpr float TexturedOne = TexturedColorOne;
constexpr float LineOne = LineColorOne;

std::int32_t roll(ruleset::Random& random) {
  return static_cast<std::int32_t>(random.next());
}

void addFlash(EvolutionObjects& objects, const EvolutionFlash& flash) {
  if (objects.flashes.size() < MaxFlashes) {
    objects.flashes.push_back(flash);
  }
}

// evl.c:421: a square on the ground.
void addRing(EvolutionObjects& objects, std::int32_t frame) {
  const std::int32_t pattern = RingPattern.at(
      static_cast<std::size_t>(frame % static_cast<std::int32_t>(RingPattern.size())));
  if (pattern != 0 && objects.rings.size() < MaxRings) {
    objects.rings.push_back(
        {.color = {RingRedBlue,
                   originalLerp(RingGreenFrom, RingGreenTo, 1, RingPatternMax, pattern),
                   RingRedBlue},
         .timer = 0});
  }
}

// evl.c:426: the palette moves toward white by a fresh roll a channel, more as the frames pass.
glm::vec3 brighten(std::int32_t frame, ruleset::Random& random) {
  const std::int32_t t = std::min(frame, BrightenFull);
  const float progress =
      static_cast<float>(t - BrightenFrom) / static_cast<float>(BrightenFull - BrightenFrom);
  const auto percent = [&] {
    return static_cast<float>(roll(random) % PercentRoll) / static_cast<float>(PercentRoll);
  };
  const float red = percent();
  const float green = percent();
  const float blue = percent();
  return glm::vec3{red, green, blue} * progress;
}

// evl.c:507: a flash over the body.
void addClimaxFlash(EvolutionObjects& objects, std::int32_t frame, glm::vec3 middle,
                    ruleset::Random& random) {
  const std::int32_t mask =
      originalLerp(ClimaxMaskFrom, ClimaxMaskTo, ClimaxBase, SwapFrame, frame);
  const std::int32_t grey =
      originalLerp(ClimaxGreyFrom, ClimaxGreyTo, ClimaxBase, SwapFrame, frame);
  const std::int32_t red = grey + (roll(random) % PercentRoll);
  const std::int32_t green = grey + (roll(random) % PercentRoll);
  const std::int32_t blue = grey + (roll(random) % PercentRoll);
  addFlash(objects,
           {.position = middle,
            .mode = 0,
            .fixedDepth = (frame & mask) == 0 ? ClimaxFront : ClimaxBack,
            .length = FlashLength,
            .scaleFrom = 0,
            .scaleTo = originalLerp(ClimaxScaleFrom, ClimaxScaleTo, ClimaxBase, SwapFrame, frame),
            .colorFrom = {red, green, blue},
            .colorTo = glm::ivec3{ClimaxGreyEnd}});
}

// EVL_renderParticle: four lines on the ground, behind everything.
void drawRing(const EvolutionRing& ring, glm::vec3 feet, const ScenePrimFrame& frame,
              rhi::TextureId white, std::vector<SortedPrim>& out) {
  const float size =
      static_cast<float>(originalLerp(RingSizeFrom, RingSizeTo, 0, RingLife, ring.timer));
  const std::array<glm::vec3, 4> corners{
      feet + glm::vec3{size, 0.0F, size}, feet + glm::vec3{size, 0.0F, -size},
      feet + glm::vec3{-size, 0.0F, -size}, feet + glm::vec3{-size, 0.0F, size}};
  const glm::vec4 color{
      static_cast<float>(originalLerp(ring.color.r, 0, 0, RingLife, ring.timer)) / LineOne,
      static_cast<float>(originalLerp(ring.color.g, 0, 0, RingLife, ring.timer)) / LineOne,
      static_cast<float>(originalLerp(ring.color.b, 0, 0, RingLife, ring.timer)) / LineOne, 1.0F};
  const auto inTable = [&](glm::vec3 p) {
    const float depth = frame.depth(p);
    return depth > OrderTableMinDepth && depth < OrderTableMaxDepth;
  };
  for (std::size_t i = 0; i < corners.size(); ++i) {
    const glm::vec3 a = corners.at(i);
    const glm::vec3 b = corners.at((i + 1) % corners.size());
    if (inTable(a) && inTable(b)) {
      addLinePrim(out, clipBehind(frame.clip(a)), clipBehind(frame.clip(b)), SortBehindAll, color,
                  white);
    }
  }
}

// EVL_renderShardSet: the broken bones' faces fly along their normals, darkening.
void drawShardSet(const EvolutionShardSet& set, const ScenePrimFrame& frame,
                  std::vector<SortedPrim>& out) {
  const float shade =
      static_cast<float>((((ShardLife - set.timer) * ShardShadeSpan) / ShardShadeSteps) +
                         ShardShadeMin) /
      TexturedOne;
  for (const BodyFace& face : set.faces) {
    const glm::vec3 offset =
        face.normal * NormalLength * static_cast<float>(set.timer) / static_cast<float>(ShardSpeed);
    ScenePrim prim = bodyFacePrim(frame, face, offset, glm::vec4{glm::vec3{shade}, 1.0F});
    BodyFace moved = face;
    for (glm::vec3& corner : moved.corners) {
      corner += offset;
    }
    out.push_back(SortedPrim{.depth = bodyFaceDepth(frame, moved), .prim = prim});
  }
}

// EVL_renderSparkStreak: a ray from bone 1 past a broken bone.
SortedPrim sparkPrim(glm::vec3 middle, glm::vec3 point, const ScenePrimFrame& frame,
                     rhi::TextureId spark, ruleset::Random& random) {
  const glm::vec3 along = point - middle;
  const float lengthSquared = glm::dot(along, along);
  const float reach =
      static_cast<float>(SparkLengthFrom + (roll(random) % (SparkLengthTo - SparkLengthFrom)));
  const glm::vec3 tip =
      lengthSquared > 0.0F ? middle + (along * reach * reach / lengthSquared) : middle;
  const auto jitter = [&] {
    return static_cast<float>((roll(random) % (2 * SparkJitter)) - SparkJitter);
  };
  const float jx = jitter();
  const float jy = jitter();
  const float jz = jitter();
  const glm::vec3 side = tip + glm::vec3{jx, jy, jz};
  const float grey =
      static_cast<float>((roll(random) % SparkGreyRoll) + SparkGreyMin) / TexturedOne;
  ScenePrim ray{.shape = ScenePrim::Shape::Triangle,
                .color = glm::vec4{glm::vec3{grey}, 1.0F},
                .texture = spark,
                .blend = ScenePrimBlend::Additive};
  const std::array<glm::vec3, 3> points{side, middle, tip};
  float depth = 0.0F;
  for (std::size_t i = 0; i < points.size(); ++i) {
    ray.corners.at(i) = {.clip = frame.clip(points.at(i)),
                         .uv = SparkTexels.at(i) / SparkImageSize};
    depth += frame.depth(points.at(i)) / static_cast<float>(points.size());
  }
  return SortedPrim{.depth = depth, .prim = ray};
}

void drawSparks(const std::vector<EvolutionSpark>& sparks, const EvolutionBody& body,
                const ScenePrimFrame& frame, rhi::TextureId spark, ruleset::Random& random,
                std::vector<SortedPrim>& out) {
  const std::optional<glm::vec3> middle = body.bonePoint(MiddleBone);
  for (const EvolutionSpark& each : sparks) {
    const std::optional<glm::vec3> point = body.bonePoint(each.bone);
    if (middle && point) {
      out.push_back(sparkPrim(*middle, *point, frame, spark, random));
    }
  }
}

} // namespace

void EvolutionEffects::start(std::uint32_t boneCount, glm::vec3 feet, std::uint32_t seed) {
  // EVL_initEvoSequence (evl.c:1300): EVL_initShardSets, EVL_resetParticles and EVL_resetSparks
  // mark the 30 shard sets, the 100 squares and the 16 rays free (timer or bone -1), so nothing of
  // an earlier scene is drawn; here the lists start empty and the caps below keep the counts.
  clear();
  random_ = ruleset::Random::original(seed);
  bones_.boneCount = boneCount;
  bones_.feet = feet;
  bones_.wired.assign(boneCount, false);
  // EVL_initEvoSequence (evl.c:1312): a key of rand() & 0xFFF for each bone from 1, then the bones
  // by increasing key (the first of equal keys first).
  constexpr std::int32_t KeyMask = 0xFFF;
  std::vector<std::pair<std::int32_t, std::uint32_t>> keys;
  for (std::uint32_t bone = 1; bone < boneCount; ++bone) {
    keys.emplace_back(roll(random_) & KeyMask, bone);
  }
  std::ranges::stable_sort(keys, {}, &std::pair<std::int32_t, std::uint32_t>::first);
  bones_.order.clear();
  for (const auto& [key, bone] : keys) {
    bones_.order.push_back(bone);
  }
}

void EvolutionEffects::clear() {
  objects_ = {};
  bones_.order.clear();
  bones_.broken = 0;
  std::ranges::fill(bones_.wired, false);
  bones_.bodyShare = FullShare;
  bones_.lift = glm::vec3{0.0F};
}

void EvolutionEffects::burst(std::int32_t frame, const EvolutionBody& body) {
  breakNext(frame, body);
}

void EvolutionEffects::breakNext(std::int32_t frame, const EvolutionBody& body) {
  // evl.c:433: the next bone of the order; a bone without an object passes to the one after.
  while (bones_.broken < bones_.order.size()) {
    const std::uint32_t bone = bones_.order[bones_.broken++];
    std::vector<BodyFace> faces = body.boneFaces(bone);
    if (faces.empty()) {
      continue;
    }
    objects_.sounds.push_back((roll(random_) % BreakSoundCount) + BreakSoundFirst);
    if (objects_.shards.size() < MaxShardSets) {
      objects_.shards.push_back({.faces = std::move(faces), .timer = 0});
    }
    if (bone < bones_.wired.size()) {
      bones_.wired[bone] = true;
    }
    if (objects_.sparks.size() < MaxSparks) {
      objects_.sparks.push_back({.bone = bone, .timer = SwapFrame - frame});
    }
    if (const std::optional<glm::vec3> point = body.bonePoint(bone)) {
      EvolutionFlash flash = BreakFlash;
      flash.position = *point;
      addFlash(objects_, flash);
    }
    return;
  }
}

void EvolutionEffects::step(std::int32_t frame, const EvolutionBody& body) {
  addRing(objects_, frame);
  if (frame >= BrightenFrom && frame < BrightenUntil) {
    bones_.lift = brighten(frame, random_);
  }
  // evl.c:429: the bones break.
  if (frame >= BreakTableFrom && frame < BreakEveryFrameFrom) {
    if (BreakTable.at(static_cast<std::size_t>(frame - BreakTableFrom)) >= 0) {
      breakNext(frame, body);
    }
  } else if (frame >= BreakEveryFrameFrom && frame < SwapFrame) {
    breakNext(frame, body);
  }
  if (frame >= ClimaxFrom && frame < SwapFrame && (frame & 1) == 0) {
    if (const std::optional<glm::vec3> middle = body.bonePoint(MiddleBone)) {
      addClimaxFlash(objects_, frame, *middle, random_);
    }
  }
  // evl.c:530: the new form, all wireframe, with its own palette.
  if (frame == SwapFrame) {
    bones_.bodyShare = 0;
    std::ranges::fill(bones_.wired, false);
    bones_.lift = glm::vec3{0.0F};
  }
  if (frame >= FillFrom && frame < FillUntil) {
    bones_.bodyShare = originalLerp(0, FullShare, FillFrom, FillTo, frame);
  }
}

void EvolutionEffects::tickObjects() {
  std::erase_if(objects_.rings, [](EvolutionRing& ring) {
    return ring.timer >= RingLife || (++ring.timer, false);
  });
  std::erase_if(objects_.shards, [](EvolutionShardSet& set) {
    return set.timer >= ShardLife || (++set.timer, false);
  });
  std::erase_if(objects_.sparks,
                [](EvolutionSpark& spark) { return spark.timer < 0 || (--spark.timer, false); });
  std::erase_if(objects_.flashes,
                [](EvolutionFlash& flash) { return ++flash.progress >= flash.length; });
}

std::vector<std::int32_t> EvolutionEffects::takeSounds() {
  return std::exchange(objects_.sounds, {});
}

bool EvolutionEffects::boneWired(std::uint32_t bone) const {
  return bones_.bodyShare != FullShare || (bone < bones_.wired.size() && bones_.wired[bone]);
}

std::vector<ScenePrim> EvolutionEffects::draw(const EvolutionBody& body,
                                              const EvolutionView& view) {
  const ScenePrimFrame& frame = view.frame;
  const rhi::TextureId white = view.images.white;
  std::vector<SortedPrim> out;
  for (const EvolutionRing& ring : objects_.rings) {
    drawRing(ring, bones_.feet, frame, white, out);
  }
  for (const EvolutionShardSet& set : objects_.shards) {
    drawShardSet(set, frame, out);
  }
  if (view.images.spark) {
    drawSparks(objects_.sparks, body, frame, *view.images.spark, random_, out);
  }
  // renderEFEFlash: the glow, mirrored into four around its point.
  if (view.images.glow) {
    for (const EvolutionFlash& flash : objects_.flashes) {
      addFlashPrims(flash, frame, view.focalLength, *view.images.glow, out);
    }
  }
  // renderWireframed: the wired bones, or the whole body while it fills in.
  for (std::uint32_t bone = 0; bone < bones_.boneCount; ++bone) {
    if (!boneWired(bone)) {
      continue;
    }
    const std::int32_t share = bones_.bodyShare != FullShare ? bones_.bodyShare : 0;
    const std::int32_t grey = WireGreyMin + (roll(random_) % (WireGreyMax - WireGreyMin));
    addWiredFaces(body.boneFaces(bone), share, grey, frame, white, out);
  }
  return sortedPrims(std::move(out));
}

} // namespace dwe::app
