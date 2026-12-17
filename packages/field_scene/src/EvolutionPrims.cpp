#include <CoreOriginalMath.hpp>
#include <EvolutionPrims.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <utility>

namespace dwe::app {
namespace {

// model.c: renderWireframed: a face is drawn textured when WIREFRAME_RNG_TABLE[index & 15] is below
// the share; otherwise as lines of one grey a bone, 0x37 + rand() % 0xC8.
constexpr std::array<std::int8_t, 16> WireTable{6,  3, 11, 8,  10, 13, 1, 4,
                                                14, 7, 12, 15, 5,  2,  9, 0};

// efe.c: renderEFEFlash and renderParticleFlash: the glow is a 64 x 64 quarter of SPOT256 at
// v 64 (u 0x40 for half 0, 0 for half 1), mirrored into four; its colour fades along math.c's sin
// (512 a turn) of 0x80 to 0x14, its size is the projection distance times the scale times 10 over
// the depth, plus a bump of up to 300 along sin of 0 to 0x1EB over 0x17 frames.
constexpr glm::vec2 EvolutionGlowImageSize{128.0F, 128.0F};
constexpr std::array<float, 2> GlowHalfU{64.0F, 0.0F};
constexpr float GlowV = 64.0F;
constexpr float GlowSide = 64.0F;
constexpr std::int32_t EvolutionGlowTexels = 63;
constexpr std::int32_t FlashShadeFrom = 0x80;
constexpr std::int32_t FlashShadeTo = 0x14;
constexpr std::int32_t FlashBumpAngle = 0x1EB;
constexpr std::int32_t FlashBumpFrames = 0x17;
constexpr std::int32_t FlashBump = 300;
constexpr std::int32_t EvolutionFlashScaleTimes = 10;
constexpr std::int32_t EvolutionFlashScaleLimit = 0x8000;
constexpr std::int32_t EvolutionFixedShift = 12;
constexpr std::int32_t SizeShift = 10;
constexpr float InFrontOfAll = -1.0e9F;

// math.c _sin: 512 a turn (0x80 is a right angle), 4096 for 1; libgte rsin is 4096 a turn.
using core::original::sin512;

glm::vec3 eyeOf(const glm::mat4& view) {
  return glm::vec3{glm::inverse(view)[3]};
}

// The TMD's corners go clockwise seen from the front (RotNclip3 keeps those).
bool facesCamera(const BodyFace& face, glm::vec3 eye) {
  const glm::vec3 back =
      glm::cross(face.corners[1] - face.corners[0], face.corners[2] - face.corners[0]);
  return glm::dot(back, eye - face.corners[0]) < 0.0F;
}

// Where a flash sorts and its centre: in front of or behind everything at a fixed entry, or at
// its depth inside the ordering table; nothing outside it.
std::optional<std::pair<glm::vec4, float>> flashPlace(const EvolutionFlash& flash,
                                                      const ScenePrimFrame& frame, float depth) {
  glm::vec4 centre = frame.clip(flash.position);
  if (flash.fixedDepth > 0 && flash.fixedDepth <= FlashFrontOrder) {
    return std::pair{clipInFront(centre), InFrontOfAll};
  }
  if (flash.fixedDepth > 0) {
    return std::pair{clipBehind(centre), SortBehindAll};
  }
  if (depth <= OrderTableMinDepth || depth >= OrderTableMaxDepth) {
    return std::nullopt;
  }
  return std::pair{centre, depth};
}

} // namespace

std::int32_t originalLerp(std::int32_t start, std::int32_t end, std::int32_t t0, std::int32_t t1,
                          std::int32_t t) {
  return core::original::lerp(start, end, t0, t1, t);
}

ScenePrim bodyFacePrim(const ScenePrimFrame& frame, const BodyFace& face, glm::vec3 offset,
                       glm::vec4 color) {
  ScenePrim prim{.shape = face.count == 4 ? ScenePrim::Shape::Quad : ScenePrim::Shape::Triangle,
                 .color = color,
                 .texture = face.texture,
                 .blend = ScenePrimBlend::Alpha};
  for (std::size_t i = 0; i < face.count; ++i) {
    prim.corners.at(i) = {.clip = frame.clip(face.corners.at(i) + offset), .uv = face.uvs.at(i)};
  }
  return prim;
}

float bodyFaceDepth(const ScenePrimFrame& frame, const BodyFace& face) {
  float sum = 0.0F;
  for (std::size_t i = 0; i < face.count; ++i) {
    sum += frame.depth(face.corners.at(i));
  }
  return sum / static_cast<float>(face.count);
}

void addLinePrim(std::vector<SortedPrim>& out, glm::vec4 from, glm::vec4 to, float depth,
                 glm::vec4 color, rhi::TextureId white) {
  ScenePrim line{.shape = ScenePrim::Shape::Line, .color = color, .texture = white};
  line.corners[0].clip = from;
  line.corners[1].clip = to;
  out.push_back(SortedPrim{.depth = depth, .prim = line});
}

std::vector<ScenePrim> sortedPrims(std::vector<SortedPrim> prims) {
  std::ranges::stable_sort(
      prims, [](const SortedPrim& a, const SortedPrim& b) { return a.depth > b.depth; });
  std::vector<ScenePrim> out;
  out.reserve(prims.size());
  for (SortedPrim& sorted : prims) {
    out.push_back(std::move(sorted.prim));
  }
  return out;
}

void addFlashPrims(const EvolutionFlash& flash, const ScenePrimFrame& frame, float focalLength,
                   rhi::TextureId image, std::vector<SortedPrim>& out) {
  const float depth = frame.depth(flash.position);
  if (depth <= 0.0F) {
    return;
  }
  const auto at = [&](std::int32_t from, std::int32_t to) {
    return originalLerp(from, to, 0, flash.length, flash.progress);
  };
  const std::int32_t fade = sin512(at(FlashShadeFrom, FlashShadeTo));
  const glm::vec3 color =
      glm::vec3{static_cast<float>((at(flash.colorFrom.r, flash.colorTo.r) * fade) >>
                                   EvolutionFixedShift),
                static_cast<float>((at(flash.colorFrom.g, flash.colorTo.g) * fade) >>
                                   EvolutionFixedShift),
                static_cast<float>((at(flash.colorFrom.b, flash.colorTo.b) * fade) >>
                                   EvolutionFixedShift)} /
      TexturedColorOne;
  const auto scaled = static_cast<std::int64_t>(focalLength) * at(flash.scaleFrom, flash.scaleTo) *
                      EvolutionFlashScaleTimes;
  std::int64_t scale = scaled / static_cast<std::int64_t>(depth);
  const std::int32_t bump = originalLerp(0, FlashBumpAngle, 0, FlashBumpFrames, flash.progress);
  scale += ((static_cast<std::int64_t>(sin512(bump)) * FlashBump) >> EvolutionFixedShift) + 1;
  if (scale >= EvolutionFlashScaleLimit || scale <= 0) {
    return;
  }
  const std::int64_t reach = (scale * EvolutionGlowTexels) >> SizeShift;
  if (reach <= 0) {
    return;
  }
  const std::optional<std::pair<glm::vec4, float>> place = flashPlace(flash, frame, depth);
  if (!place) {
    return;
  }
  const SceneGlow glow{.centre = place->first,
                       .half = static_cast<float>(reach + 1),
                       .color = color,
                       .texture = image,
                       .texel = {GlowHalfU.at(static_cast<std::size_t>(flash.mode & 1)), GlowV},
                       .side = glm::vec2{GlowSide},
                       .imageSize = EvolutionGlowImageSize,
                       .blend = flash.mode == FlashSubtractMode ? ScenePrimBlend::Subtractive
                                                                : ScenePrimBlend::Additive};
  for (const ScenePrim& quarter : glowQuarters(glow)) {
    out.push_back(SortedPrim{.depth = place->second, .prim = quarter});
  }
}

void addWiredFaces(std::span<const BodyFace> faces, const WireLook& look,
                   const ScenePrimFrame& frame, rhi::TextureId white,
                   std::vector<SortedPrim>& out) {
  const glm::vec3 eye = eyeOf(frame.view);
  const glm::vec4 color{glm::vec3{static_cast<float>(look.grey) / LineColorOne}, 1.0F};
  for (const BodyFace& face : faces) {
    if (!facesCamera(face, eye)) {
      continue;
    }
    const float depth = bodyFaceDepth(frame, face);
    if (WireTable.at(face.index & 0xF) < look.share) {
      out.push_back(
          SortedPrim{.depth = depth,
                     .prim = bodyFacePrim(frame, face, glm::vec3{0.0F},
                                          look.shade ? look.shade(face) : glm::vec4{1.0F})});
      continue;
    }
    // LINE_F4: a triangle closed, a quad through 0 1 3 2.
    const std::array<std::size_t, 4> path = face.count == 4
                                                ? std::array<std::size_t, 4>{0, 1, 3, 2}
                                                : std::array<std::size_t, 4>{0, 1, 2, 0};
    for (std::size_t i = 0; i + 1 < path.size(); ++i) {
      addLinePrim(out, frame.clip(face.corners.at(path.at(i))),
                  frame.clip(face.corners.at(path.at(i + 1))), depth, color, white);
    }
  }
}

std::int32_t wireTableEntry(std::uint32_t index) {
  return WireTable.at(index & 0xF);
}

} // namespace dwe::app
