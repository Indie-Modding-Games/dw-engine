#pragma once

#include <AssetsImage.hpp>
#include <CoreMath.hpp>
#include <MapCamera.hpp>
#include <MapLayeredTextures.hpp>
#include <MapLayers.hpp>
#include <RenderDrawer.hpp>

#include <map/MapHaze.hpp>
#include <map/MapHdSampling.hpp>
#include <map/MapLayeredPipelines.hpp>
#include <map/MapLayeredPush.hpp>
#include <map/MapLayeredQuads.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace dwe::render {

// map_cover.slang's push constants, field for field.
struct CoverPush {
  std::uint32_t cover = 0;
  float near = 0.0F;
  float far = 0.0F;
  std::uint32_t screen = 0;
  std::uint32_t screenShiftX = 0;
  std::uint32_t screenShiftY = 0;
  float from = 0.0F;
  float to = 1.0F;
  float opacity = 1.0F;
  float nearClip = MapNearClip;
  float farClip = MapFarClip;
  // The haze's pictures, as LayeredPush has them, its colour and how much there is.
  std::uint32_t hazeNoise = 0;
  std::uint32_t hazeGround = 0;
  std::array<float, 4> haze{};
};
static_assert(sizeof(CoverPush) <= 128);

// The side of the squares a cover is drawn in, in background pixels: those with nothing are not.
inline constexpr float CoverCell = 32.0F;

// The rows of cells of a cover that hold something, each run as one rectangle of the background.
[[nodiscard]] std::vector<PixelRect> coverRects(const assets::Image& cover, glm::vec2 mapSize);

// What a character walks behind on a map in layers: the ground's own pixels drawn again over
// whatever is farther than the cover's depth, with the haze that is over them.
class MapLayeredCover {
public:
  void load(const assets::MapCover& cover, const assets::Image& image, LayeredTexture texture,
            glm::vec2 mapSize);
  void release() { rects_.clear(); }
  // Draws it over the characters. The pieces go after it, for the ground has them only as holes,
  // and then hide() leaves its depth. Needs the ground in the target this frame
  // (MapHdSampling::screen).
  void draw(DrawContext& context, const MapCamera& camera, const MapHdSampling& ground,
            const MapLayeredPipelines& pipelines, float shade, const LayeredPush& hours,
            const std::optional<HazeShown>& haze);
  // What is drawn from here on goes behind what covers whole.
  void hide(DrawContext& context, const MapLayeredPipelines& pipelines);

private:
  assets::MapCover cover_;
  LayeredTexture texture_;
  glm::vec2 mapSize_{1.0F};
  std::vector<PixelRect> rects_;
  MapLayeredQuads quads_;
  // This frame's draw, nothing when no cover is seen.
  std::optional<rhi::UploadAllocation> drawn_;
  CoverPush push_;
};

} // namespace dwe::render
