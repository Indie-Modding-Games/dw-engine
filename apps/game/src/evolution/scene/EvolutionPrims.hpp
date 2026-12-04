#pragma once

#include <glm/glm.hpp>

#include <array>
#include <cstdint>
#include <functional>
#include <span>
#include <vector>

#include "body_face.hpp"
#include "scene_prims.hpp"

namespace dwe::app {

// effect_common.c: lerp, kept whole: past t1 the result wraps instead of stopping at `end`.
[[nodiscard]] std::int32_t originalLerp(std::int32_t start, std::int32_t end, std::int32_t t0,
                                        std::int32_t t1, std::int32_t t);

// A primitive with the depth the original sorts it by (its ordering-table key).
struct SortedPrim {
  float depth = 0.0F;
  ScenePrim prim;
};

// The primitives back to front, the first of equal depths first.
[[nodiscard]] std::vector<ScenePrim> sortedPrims(std::vector<SortedPrim> prims);

// model.c: WIREFRAME_RNG_TABLE[index & 15]: renderWireframed draws a face textured when it is below
// the share, and the death breaks the faces whose entry is a wave's (dooa.c:
// DOOA_spawnBoneShards).
[[nodiscard]] std::int32_t wireTableEntry(std::uint32_t index);

// Colours of 0x80 are 1 on a textured primitive; a line's are 0 to 255.
inline constexpr float TexturedColorOne = 128.0F;
inline constexpr float LineColorOne = 255.0F;
// The original's ordering table holds depths over 16 between 0x20 and 0x1000.
inline constexpr float OrderTableMinDepth = 0x20 * 16.0F;
inline constexpr float OrderTableMaxDepth = 0x1000 * 16.0F;
// A sort depth behind everything.
inline constexpr float SortBehindAll = 1.0e9F;

// A face moved by `offset`, alpha blended in `color`.
[[nodiscard]] ScenePrim bodyFacePrim(const ScenePrimFrame& frame, const BodyFace& face,
                                     glm::vec3 offset, glm::vec4 color);
// The mean depth of a face's corners.
[[nodiscard]] float bodyFaceDepth(const ScenePrimFrame& frame, const BodyFace& face);
// A line between two clip points.
void addLinePrim(std::vector<SortedPrim>& out, glm::vec4 from, glm::vec4 to, float depth,
                 glm::vec4 color, rhi::TextureId white);

// A flash of efe.c: EFECreateFlash, as the evolution makes them.
struct EvolutionFlash {
  glm::vec3 position{0.0F};
  // 0 or 1: which half of the glow image it draws (MAIN_D_8013421C); 0x20 draws half 0
  // subtracted from the screen (renderEFEFlash: getTPage(1, 2, ...)).
  std::int32_t mode = 0;
  // An ordering-table entry it is sorted at, or <= 0 to sort it at its depth. An entry up to
  // FlashFrontOrder draws in front of everything, a farther one behind everything.
  std::int32_t fixedDepth = -1;
  std::int32_t length = 0;
  std::int32_t scaleFrom = 0;
  std::int32_t scaleTo = 0;
  glm::ivec3 colorFrom{0};
  glm::ivec3 colorTo{0};
  std::int32_t progress = 0;
};

inline constexpr std::int32_t FlashFrontOrder = 0x22;
inline constexpr std::int32_t FlashSubtractMode = 0x20;

// efe.c: renderEFEFlash: a flash's glow (the glow image), mirrored into four around its point.
void addFlashPrims(const EvolutionFlash& flash, const ScenePrimFrame& frame, float focalLength,
                   rhi::TextureId image, std::vector<SortedPrim>& out);

// The spark streaks' corners (DOO2_renderSparkStreak, EVL_renderSparkStreak) in DEFEFF (palette 1).
inline constexpr glm::vec2 SparkStreakImageSize{256.0F, 48.0F};
inline constexpr std::array<glm::vec2, 3> SparkStreakTexels{
    glm::vec2{95.0F, 32.0F}, glm::vec2{95.0F, 39.0F}, glm::vec2{48.0F, 32.0F}};

// model.c: renderWireframed's grey for an object's lines: WIREFRAME_COLOR_MIN + rand() %
// (WIREFRAME_COLOR_MAX - WIREFRAME_COLOR_MIN).
inline constexpr std::int32_t WireGreyMin = 0x37;
inline constexpr std::int32_t WireGreyMax = 0xFF;

// How model.c: renderWireframed draws an object: of its faces turned to the camera, those whose
// WIREFRAME_RNG_TABLE entry is below `share` textured, the others as lines of `grey` (0 to 255).
// `shade` gives a textured face's colour (NormalColorCol3's lighting); white without it.
struct WireLook {
  std::int32_t share = 0;
  std::int32_t grey = 0;
  std::function<glm::vec4(const BodyFace&)> shade;
};

void addWiredFaces(std::span<const BodyFace> faces, const WireLook& look,
                   const ScenePrimFrame& frame, rhi::TextureId white, std::vector<SortedPrim>& out);

} // namespace dwe::app
