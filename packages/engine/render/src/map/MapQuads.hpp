#pragma once

#include <CommandList.hpp>
#include <CoreMath.hpp>
#include <MapCamera.hpp>
#include <MapImages.hpp>
#include <RenderDrawer.hpp>

#include <map/MapPipelines.hpp>
#include <map/MapPush.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace dwe::render {

// One vertex of map.slang.
struct MapVertex {
  glm::vec4 position;
  glm::vec2 uv;
  glm::uvec2 textures;
  glm::vec4 color;
  // How the texels are sampled and, for a cut-out, the texture the colours come from.
  glm::uvec2 sampling;
  glm::vec2 sourceUv;
  // The texels the smooth filter may read: first x, first y, last x, last y.
  glm::vec4 rect;
};

// map.slang: a texture whose texels are colours, not indices into a palette texture.
inline constexpr std::uint32_t NoPalette = rhi::TextureId::InvalidIndex;

// How map.slang samples a quad's texels: its Sampling constants.
enum class Sampling : std::uint32_t {
  Sharp = 0,
  Smooth = 1,
  Cutout = 2,
  // HD scenery's background pass, and the reads of what it drew (MapPush::screen).
  Prefilter = 3,
  Screen = 4,
  CutoutScreen = 5,
  // The background pass at best quality: the upscaled background resampled.
  UpscaledPrefilter = 6,
};

// How a semi-transparent sprite's texels are drawn (map.slang): all drawn ones, those without STP
// or those with.
enum class TexelFilter : std::uint8_t { All = 0, Plain = 1, SemiTransparent = 2 };

// A quad's sampling (map.slang): the original's pixels by default; with HD scenery the smooth
// filter over `rect` (texels, first and last), reading the colours from `source` between
// sourceMin and sourceMax (uv) for a cut-out.
struct QuadSampling {
  Sampling mode = Sampling::Sharp;
  std::uint32_t source = NoPalette;
  glm::vec2 sourceMin{0.0F};
  glm::vec2 sourceMax{0.0F};
  glm::vec4 rect{0.0F};
};

// A textured rectangle: its corners already in clip space (top-left, top-right, bottom-left,
// bottom-right), its texels and what multiplies them.
struct MapQuad {
  std::array<glm::vec4, 4> corners;
  glm::vec2 uvMin{0.0F};
  glm::vec2 uvMax{1.0F};
  glm::uvec2 textures{0};
  glm::vec4 color{1.0F};
  QuadSampling sampling;
};

// A run of quads drawn with one pipeline and texel filter.
struct MapRun {
  assets::SpriteBlend blend;
  TexelFilter texels;
  std::uint32_t first;
  std::uint32_t count;
};

// The runs of a draw: every one in its order, only the solid ones, or only the see-through ones,
// which leave no depth and so go after whatever may lie behind them.
enum class RunPart : std::uint8_t { Whole, Solid, SeeThrough };

// The corners of a rectangle of the background at a view depth, in clip space.
std::array<glm::vec4, 4> backgroundCorners(const MapCamera& camera, glm::vec2 min, glm::vec2 max,
                                           float depth);

// How a depth layer's blend is drawn: the opacity the pipeline's blend uses, as rhi::BlendMode
// documents.
float blendAlpha(assets::SpriteBlend blend);

// The vertices and runs of one draw of the map, kept between frames to draw without allocating.
class MapQuads {
public:
  void clear();
  [[nodiscard]] bool empty() const { return vertices_.empty(); }
  [[nodiscard]] std::uint32_t size() const { return static_cast<std::uint32_t>(vertices_.size()); }
  // Adds a quad as two triangles.
  void add(const MapQuad& quad);
  // Adds a quad drawn opaque and in one run.
  void addOpaque(const MapQuad& quad);
  // Adds a sprite's quad with its blend: opaque, or its texels without STP opaque and a second
  // quad mixing those with STP.
  void addBlended(const MapQuad& quad, assets::SpriteBlend blend);
  // Copies the vertices to this frame's upload memory; nothing, logged once, when there is no
  // room.
  [[nodiscard]] std::optional<rhi::UploadAllocation> upload(DrawContext& context);
  // Draws the runs of a part with their pipeline and texel filter.
  void drawRuns(rhi::CommandList& commands, const MapPipelines& pipelines, MapPush push,
                RunPart part = RunPart::Whole) const;

private:
  void addToRun(assets::SpriteBlend blend, TexelFilter texels, std::uint32_t first);

  std::vector<MapVertex> vertices_;
  std::vector<MapRun> runs_;
  bool uploadWarned_ = false;
};

} // namespace dwe::render
