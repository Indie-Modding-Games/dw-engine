#include "death/death/DeathIris.hpp"

#include <algorithm>

#include "evolution/scene/EvolutionEffects.hpp"

namespace dwe::app {
namespace {

// murd.c: MURD_renderIris and dooa.c: DOOA_renderIrisWindow: the iris closes from 200 to 0 (in
// 128ths of the glow's scale); its ring is SPOT256's top left 64 x 64 quarter (u 0, v 0x80 of its
// page) mirrored into four, its rectangles that page's texel (0, 0x80), white; both subtracted
// (getTPage(1, 2, ...)) at 0x80. The rectangles' edge overlaps the ring by lerp(4, 1, 0x1860, 0).
constexpr std::int32_t IrisOpen = 200;
constexpr std::int32_t IrisScaleShift = 12;
constexpr std::int32_t IrisScaleDivisor = 128;
constexpr std::int32_t IrisEdgeShift = 8;
constexpr std::int32_t IrisCoversShift = 4;
constexpr std::int32_t IrisThickFrom = 4;
constexpr std::int32_t IrisThickTo = 1;
constexpr std::int32_t IrisThickRadius = 0x1860;
constexpr float IrisImageSide = 128.0F;
constexpr float IrisQuarter = 64.0F;
constexpr std::int32_t IrisTexels = 63;
constexpr std::int32_t IrisSizeShift = 10;
constexpr float IrisWhiteTexels = 3.0F;
// Far past any screen edge, in original pixels.
constexpr float ScreenBeyond = 4096.0F;

} // namespace

std::int32_t irisRadius(std::int32_t start, std::int32_t end, std::int32_t frame) {
  const std::int32_t at = std::min(frame, end);
  return (originalLerp(IrisOpen, 0, start, end, at) << IrisScaleShift) / IrisScaleDivisor;
}

bool irisWithinPartner(std::int32_t radius, float partnerPixels) {
  return static_cast<float>(radius >> IrisCoversShift) <= partnerPixels;
}

std::vector<ScenePrim> irisPrims(glm::vec4 centre, std::int32_t radius, rhi::TextureId spot) {
  std::vector<ScenePrim> prims;
  const auto quad = [&](glm::vec2 from, glm::vec2 to, glm::vec2 uvFrom, glm::vec2 uvTo) {
    ScenePrim prim{.shape = ScenePrim::Shape::Quad,
                   .color = glm::vec4{1.0F},
                   .texture = spot,
                   .blend = ScenePrimBlend::Subtractive};
    prim.corners[0] = {.clip = centre, .offset = from, .uv = uvFrom};
    prim.corners[1] = {.clip = centre, .offset = {to.x, from.y}, .uv = {uvTo.x, uvFrom.y}};
    prim.corners[2] = {.clip = centre, .offset = {from.x, to.y}, .uv = {uvFrom.x, uvTo.y}};
    prim.corners[3] = {.clip = centre, .offset = to, .uv = uvTo};
    prims.push_back(prim);
  };
  // renderParticleFlash: the ring, each quarter's outer corner on the image's top left.
  const std::int32_t reach = (radius * IrisTexels) >> IrisSizeShift;
  if (reach > 0) {
    const float half = static_cast<float>(reach + 1);
    const glm::vec2 uvTo{IrisQuarter / IrisImageSide};
    for (const glm::vec2 sign : {glm::vec2{-1.0F, -1.0F}, glm::vec2{1.0F, -1.0F},
                                 glm::vec2{-1.0F, 1.0F}, glm::vec2{1.0F, 1.0F}}) {
      quad(sign * half, glm::vec2{0.0F}, glm::vec2{0.0F}, uvTo);
    }
  }
  // The rectangles, from the ring's square to the screen's edges.
  const auto edge = static_cast<float>((radius << IrisEdgeShift) >> IrisScaleShift);
  const auto thickness =
      static_cast<float>(originalLerp(IrisThickFrom, IrisThickTo, IrisThickRadius, 0, radius));
  const glm::vec2 white{IrisWhiteTexels / IrisImageSide};
  quad({-ScreenBeyond, -ScreenBeyond}, {-edge + thickness, ScreenBeyond}, glm::vec2{0.0F}, white);
  quad({edge - thickness, -ScreenBeyond}, {ScreenBeyond, ScreenBeyond}, glm::vec2{0.0F}, white);
  if (edge > 0.0F) {
    quad({-edge, -ScreenBeyond}, {edge, -edge + thickness}, glm::vec2{0.0F}, white);
    quad({-edge, edge - thickness}, {edge, ScreenBeyond}, glm::vec2{0.0F}, white);
  }
  return prims;
}

} // namespace dwe::app
