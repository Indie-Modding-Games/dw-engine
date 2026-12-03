#pragma once

#include <dwe/assets/image.hpp>
#include <dwe/core/error.hpp>
#include <dwe/core/math.hpp>
#include <dwe/render/drawer.hpp>
#include <dwe/render/map_camera.hpp>
#include <dwe/render/map_cutouts.hpp>
#include <dwe/render/map_layers.hpp>
#include <dwe/render/map_scene.hpp>
#include <dwe/render/renderer.hpp>
#include <dwe/render/scenery_upscale.hpp>
#include <dwe/render/upscale_cache.hpp>
#include <dwe/rhi/pipeline.hpp>

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <thread>
#include <vector>

namespace dwe::render {

// An upright, camera-facing marker standing on a world point, drawn with depth like a model: for
// debugging the camera and the depth layers before the models exist.
struct MapMarker {
  glm::vec3 feet{0.0F};
  float width = 60.0F;
  float height = 160.0F;
  glm::vec4 color{1.0F, 0.2F, 0.6F, 1.0F};
};

// A textured quad in the world, drawn with depth after the markers and before the depth layers:
// upright and facing the camera, centred on its point, as the original's items on the ground
// (item.c: renderOverworldItem), or flat on the ground around it, as their shadows
// (renderDroppedItemShadow).
struct MapBillboard {
  glm::vec3 centre{0.0F};
  // World units: the width and height of an upright one, the x and z sides of a flat one.
  glm::vec2 size{0.0F};
  bool flat = false;
  // A texture of addBillboardTexture, and the rectangle of it drawn, in texels.
  std::size_t texture = 0;
  glm::vec2 texel{0.0F};
  glm::vec2 texels{0.0F};
  // A semi-transparent one mixes its texels with STP with this blend and draws the others opaque,
  // as the depth-layer sprites.
  assets::SpriteBlend blend = assets::SpriteBlend::Opaque;
  // Multiplies the texels' colours: the original's 0x80 is 1.
  glm::vec3 color{1.0F};
  // An upright one's point on the centre, as fractions of its size from its top-left corner, and
  // its turn on screen around it, clockwise in radians (GsSPRITE mx, my and rotate). A flat one
  // turns about the world's up instead: its x side runs along (cos turn, 0, sin turn).
  glm::vec2 pivot{0.5F};
  float turn = 0.0F;
  // An upright card that does not face the camera: the unit world direction its texels run along
  // (left to right), standing on the world's up. A flat one ignores it.
  std::optional<glm::vec3> card = std::nullopt;
};

// A colour grade of the scenery (the background, the depth layers and the billboards; never the
// models or the bars): greens turned toward another hue, then the saturation, a gain per channel
// and a lift. An engine improvement (the seasons, game::weather); the neutral grade draws the
// colours exactly as they are.
struct MapGrade {
  // Hue in degrees the greens turn toward, and how far, 0 to 1.
  float foliageHue = 0.0F;
  float foliage = 0.0F;
  // 1 as it is, 0 grey.
  float saturation = 1.0F;
  glm::vec3 gain{1.0F};
  // Added to every channel.
  float lift = 0.0F;

  [[nodiscard]] bool neutral() const {
    return foliage <= 0.0F && saturation == 1.0F && gain == glm::vec3{1.0F} && lift == 0.0F;
  }
};

// How long the original fades the background palette when the time of day changes: 25 frames of its
// 20 per second (map.c: tickDaytimeTransition).
inline constexpr double TimeOfDayFadeSeconds = 25.0 / MapDepthLayers::FramesPerSecond;

// How far toward the new palette the original shows a fade that is `progress` (0 to 1) through:
// map.c: tickDaytimeTransition moves each colour A - (A - B) / (6 - frame / 5) of the way from the
// old palette, so the fade steps through 1/6, 1/5, 1/4, 1/3 and 1/2, five frames each, and jumps to
// the new palette at the end.
double timeOfDayFadeShown(double progress);

// Draws a field map (apps/docs/formats/maps.md, ADR 0020): the prerendered background of the
// current time of day, then the ground billboards (the characters' shadows), then, after the models
// drawn with camera(), the depth-layer sprites with depth so they cover the models behind them, and
// black bars where the background does not reach. Put backgroundDrawer() first in the scene pass,
// groundDrawer() next, the models after it and layerDrawer() last.
class MapRenderer {
public:
  // The renderer must outlive the map renderer.
  static core::Result<std::unique_ptr<MapRenderer>> create(Renderer& renderer);

  MapRenderer(const MapRenderer&) = delete;
  MapRenderer& operator=(const MapRenderer&) = delete;
  MapRenderer(MapRenderer&&) = delete;
  MapRenderer& operator=(MapRenderer&&) = delete;
  ~MapRenderer();

  // Queues the uploads of a map's background, palettes and sprite textures and sets up its camera
  // and depth layers, showing the palette variant `variant` (MapSceneData::backgroundVariant).
  // Nothing waits for the GPU: call it between frames, and the map draws in the next one. Fails,
  // keeping no map, when the map has no background palette or a texture cannot be made.
  core::Result<void> setMap(const MapSceneData& scene, std::size_t variant);
  // Uploads the background's indices and the sprite textures again from `images`, the map set
  // last with some pixels changed (the signs of another language): sizes and sprite textures must
  // match it. Returns false, with a warning, when an upload fails.
  bool updateImages(const assets::MapImages& images);

  // Switches to another palette variant, fading over fadeSeconds (0 switches at once). A switch
  // during a fade continues from the colours shown at that moment.
  void setVariant(std::size_t variant, double fadeSeconds = TimeOfDayFadeSeconds);
  // Multiplies the background's and the depth layers' colours, from 1 (as they are) to 0 (black):
  // a scene fading the map's palettes to black.
  void setShade(float shade) { shade_ = shade; }
  // Grades the scenery's colours (MapGrade), until changed; neutral by default.
  void setGrade(const MapGrade& grade) { grade_ = grade; }
  [[nodiscard]] const MapGrade& grade() const { return grade_; }

  // HD scenery (an engine improvement, on by default): the background and the depth layers drawn
  // through map.slang's smooth filter at the window's resolution, cut-outs of the background
  // (MapCutouts) taking their colours from it. Only the look changes: the camera, every position,
  // which pixels are drawn and what covers what stay the original's. Off draws the original's
  // pixels, sharp.
  void setHdScenery(bool on);
  [[nodiscard]] bool hdScenery() const { return hdScenery_; }
  // Whether the map shown has the player's images of its background (drawn with HD scenery's
  // background pass even with the option off).
  [[nodiscard]] bool hasReplacement() const { return replacement_.has_value(); }

  // How HD scenery draws the background (with the option on). Smooth filters the original's texels
  // at the window's resolution (map.slang's sampleSmooth). Upscaled, the best and the default,
  // doubles the background once per map with the engine's edge-directed upscaler
  // (scenery_upscale.hpp: dithering melted, a light adaptive sharpen), on a thread of its own and
  // kept in the upscale cache, then resamples that to the window; until it is ready, and when it
  // cannot be made, Smooth draws. The depth layers and the cut-outs read what the background pass
  // drew, so they match it either way.
  enum class SceneryQuality : std::uint8_t { Smooth, Upscaled };
  void setSceneryQuality(SceneryQuality quality);
  [[nodiscard]] SceneryQuality sceneryQuality() const { return quality_; }
  // Where the upscaled backgrounds are kept between runs; without one each is made again.
  void setUpscaleCache(std::shared_ptr<const UpscaleCache> cache) {
    upscaleCache_ = std::move(cache);
  }
  // Whether the background shown is the upscaled one (the upscale is done and uploaded).
  [[nodiscard]] bool sceneryUpscaled() const { return upscaledReady_; }
  // Waits, at most `timeout`, for the background's upscale to finish (tests, autotest captures);
  // the next frame then uploads it. Returns whether it finished.
  bool waitForUpscale(std::chrono::milliseconds timeout) const;
  // HD scenery's background pass for FrameDesc::textureScenes, while the map's background is shown
  // with the option on: it keeps the background filtered in a target the window's size, which the
  // background and the cut-outs then read with one load per pixel instead of filtering. The target
  // wraps around as the camera scrolls (a pixel of the background scaled to the window stays at
  // the same place in it), so a frame filters only the strip the scroll uncovered, and all of it
  // when the colours, the window's size or the map change. Without the pass (the first frame, a
  // frame after the window changed size) both filter on the fly, with the same result.
  [[nodiscard]] std::optional<TextureScene> hdSceneryScene() const;

  // Advances the sprite animations by animationSeconds and the palette fade by fadeSeconds (a game
  // may pause one and not the other), and sets the world point the camera centres on. The camera
  // takes the size of the frame's targets when backgroundDrawer() prepares, before the drawers
  // after it.
  void update(double animationSeconds, double fadeSeconds, glm::vec3 worldFocus);
  // A background pixel the camera centres on in place of the world focus, until cleared: a
  // minigame that scrolls the view itself (the fishing's camera: fish.c: FISH_scrollCameraTo).
  void setFocusPixel(std::optional<glm::vec2> pixel) { focusPixel_ = pixel; }

  // Markers drawn by layerDrawer() before the depth layers, so the layers cover them as they cover
  // models.
  // The camera's shake (MapCamera::setShake), in background pixels.
  void setShake(glm::vec2 offset) { camera_.setShake(offset); }
  void setMarkers(std::span<const MapMarker> markers) {
    markers_.assign(markers.begin(), markers.end());
  }

  // Uploads a texture for billboards: RGBA whose alpha is 0 (not drawn), 128 (STP) or 255. It
  // stays across maps until the map renderer goes. Returns its index for MapBillboard::texture.
  core::Result<std::size_t> addBillboardTexture(const assets::Image& image);

  // Billboards drawn by layerDrawer() after the markers, in this order, until replaced.
  void setBillboards(std::span<const MapBillboard> billboards) {
    billboards_.assign(billboards.begin(), billboards.end());
  }

  // Billboards drawn by groundDrawer() right after the background, before the models, in this
  // order, until replaced: what lies on the ground under everything, as the characters' shadows
  // the original sorts behind everything (drop_shadow.c: renderDropShadow, ordering table 0xFFD).
  // The models cover them, the depth layers too; not drawn with a stage camera.
  void setGroundBillboards(std::span<const MapBillboard> billboards) {
    groundBillboards_.assign(billboards.begin(), billboards.end());
  }

  [[nodiscard]] bool hasMap() const { return hasMap_; }

  // A camera of a stage of its own instead of the map's (a tournament arena: std_setup.c:
  // STD_initializeTournament): while set, camera() is it, centred on its background, and neither
  // the background nor the depth layers are drawn (the models stand on the cleared frame); the
  // markers, the billboards and the bars stay. Unset, the map's camera is back.
  void setStageCamera(const std::optional<MapCameraDesc>& desc);
  // The map's camera, or the stage's: the view and projection models must be drawn with. Only
  // valid with a map; sized to the frame being drawn once backgroundDrawer() has prepared it.
  [[nodiscard]] const MapCamera& camera() const { return stageCamera_ ? *stageCamera_ : camera_; }
  // The map's own camera, a stage's camera set or not: where the field's camera points.
  [[nodiscard]] const MapCamera& mapCamera() const { return camera_; }

  [[nodiscard]] MapDepthLayers& layers() { return layers_; }

  [[nodiscard]] Drawer& backgroundDrawer() { return background_; }
  [[nodiscard]] Drawer& groundDrawer() { return ground_; }
  [[nodiscard]] Drawer& layerDrawer() { return foreground_; }

private:
  class BackgroundDrawer final : public Drawer {
  public:
    explicit BackgroundDrawer(MapRenderer& owner) : owner_(&owner) {}
    void prepare(PrepareContext& context) override { owner_->prepare(context); }
    void draw(DrawContext& context) override { owner_->drawBackground(context); }

  private:
    MapRenderer* owner_;
  };

  class LayerDrawer final : public Drawer {
  public:
    explicit LayerDrawer(MapRenderer& owner) : owner_(&owner) {}
    void draw(DrawContext& context) override { owner_->drawLayers(context); }

  private:
    MapRenderer* owner_;
  };

  class GroundDrawer final : public Drawer {
  public:
    explicit GroundDrawer(MapRenderer& owner) : owner_(&owner) {}
    void draw(DrawContext& context) override { owner_->drawGround(context); }

  private:
    MapRenderer* owner_;
  };

  class HdSceneryDrawer final : public Drawer {
  public:
    explicit HdSceneryDrawer(MapRenderer& owner) : owner_(&owner) {}
    void draw(DrawContext& context) override { owner_->drawHdScenery(context); }

  private:
    MapRenderer* owner_;
  };

  struct Pipelines {
    rhi::GraphicsPipeline background;
    rhi::GraphicsPipeline opaque;
    rhi::GraphicsPipeline alpha;
    rhi::GraphicsPipeline additive;
    rhi::GraphicsPipeline subtractive;
  };

  // A texture of the sprite sheet: its id, its size, and whether its texels index the background's
  // palettes.
  struct SpriteTexture {
    TextureId id;
    glm::vec2 size{0.0F};
    bool timeOfDayPalette = false;
    // For HD scenery, a time-of-day texture's indices and its colours with the palette resolved
    // last, so the smooth filter reads one texel per tap.
    std::vector<std::uint8_t> indices;
    TextureId colors{};
  };

  // One vertex of map.slang.
  struct Vertex {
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

  // How a semi-transparent sprite's texels are drawn (map.slang): all drawn ones, those without STP
  // or those with.
  enum class TexelFilter : std::uint8_t { All = 0, Plain = 1, SemiTransparent = 2 };

  // A run of layer quads drawn with one pipeline and texel filter.
  struct Run {
    assets::SpriteBlend blend;
    TexelFilter texels;
    std::uint32_t first;
    std::uint32_t count;
  };

  MapRenderer(Renderer& renderer, Pipelines pipelines, TextureId black);

  core::Result<TextureId> makeTexture(rhi::Extent extent, std::span<const std::byte> pixels);
  void releaseMap();
  // Writes the colours shown now to the snapshot row of the palette texture, to fade from them.
  bool snapshotPalette();
  void prepare(PrepareContext& context);
  void drawBackground(DrawContext& context);
  void drawLayers(DrawContext& context);
  void drawGround(DrawContext& context);
  // Adds a billboard's quads (and runs) to the frame's vertices, as `shown` sees it.
  void appendBillboard(const MapBillboard& billboard, const MapCamera& shown);
  [[nodiscard]] const rhi::GraphicsPipeline& pipelineOf(assets::SpriteBlend blend) const;
  // HD scenery's background pass, into hdTarget_.
  void drawHdScenery(DrawContext& context);
  // Makes hdTarget_ the window's size (a new one when the window changed size).
  void keepHdTarget(rhi::Extent extent);
  void releaseHdTarget();
  // Whether hdTarget_ holds what the window shows this frame, for targets of this size.
  [[nodiscard]] bool hdTargetReady(rhi::Extent extent) const {
    return hdTarget_.valid() && hdTargetFilled_ && hdTargetExtent_ == extent &&
           hdFilledShift_ == hdShift_;
  }
  // Where hdTarget_ has the window's top-left pixel (MapPush::screenShiftX and Y).
  [[nodiscard]] glm::uvec2 hdScreenShift() const;
  void addToRun(assets::SpriteBlend blend, TexelFilter texels, std::uint32_t first);
  // HD scenery reads the background's colours, not its indices: this keeps backgroundColors_ the
  // background with the palette shown now (the fade's mix, as map.slang's texelAt makes it). At
  // load time a new texture is uploaded at once; later it is queued.
  void resolveBackgroundColors(bool atLoad);
  // Makes or updates `texture` with the colours of `indices` (width x height) in `palette`.
  bool resolveColors(TextureId& texture, rhi::Extent extent, std::span<const std::uint8_t> indices,
                     std::span<const assets::PaletteColor> palette, bool atLoad);
  void warnUploadFailure(std::size_t bytes);
  // The upscaled background: starts making it for the map shown (cancelling one under way), takes a
  // finished one in and uploads it, drops it.
  void startUpscale();
  void cancelUpscale();
  void pollUpscale();
  void uploadUpscaled(const UpscaledScenery& scenery);
  void releaseUpscaled();
  // How much of each palette variant a palette row is (the snapshot row a mix of them), and the
  // colours shown now.
  [[nodiscard]] std::vector<double> rowWeights(std::uint32_t row) const;
  [[nodiscard]] std::vector<double> shownWeights() const;

  Renderer* renderer_;
  Pipelines pipelines_;
  TextureId black_;
  BackgroundDrawer background_{*this};
  LayerDrawer foreground_{*this};
  GroundDrawer ground_{*this};
  HdSceneryDrawer hdSceneryDrawer_{*this};
  std::array<Drawer*, 1> hdSceneryDrawers_{&hdSceneryDrawer_};

  // The default camera until a map is set; hasMap_ says whether it is one.
  MapCamera camera_{MapCameraDesc{}};
  // setStageCamera's.
  std::optional<MapCamera> stageCamera_;
  glm::vec3 focus_{0.0F};
  std::optional<glm::vec2> focusPixel_;
  bool hasMap_ = false;
  MapDepthLayers layers_;
  // The background's palette indices; the palette texture has a row of 256 colours per variant and
  // a last row, the snapshot, with the colours of an interrupted fade.
  TextureId backgroundIndices_{};
  TextureId palettes_{};
  std::vector<std::vector<assets::PaletteColor>> paletteRows_;
  std::vector<SpriteTexture> spriteTextures_;
  std::vector<assets::MapSpriteSheet::Placement> placements_;
  MapCutouts cutouts_;
  bool hdScenery_ = true;
  // HD scenery draws the map: the option is on, or the background has the player's images.
  [[nodiscard]] bool hdActive() const { return hdScenery_ || replacement_.has_value(); }
  // For HD scenery: the background's indices, and its colours with the palette resolved last
  // (resolvedPalette_), made when first needed.
  assets::IndexedImage backgroundIndexCopy_;
  TextureId backgroundColors_{};
  std::vector<assets::PaletteColor> resolvedPalette_;
  std::vector<assets::PaletteColor> resolvedTexels_;
  // The background filtered at the window's size (Renderer::createSceneTexture) and its size. The
  // background scaled to the window (pixel p of it at p * scale) is kept with its pixel u at u
  // modulo the target's size; the window's pixel w shows the scaled background's w + hdShift_, the
  // scroll in window pixels rounded (half a window pixel at most from where the quad is). The
  // target holds the window's pixels for hdFilledShift_ when hdTargetFilled_.
  TextureId hdTarget_{};
  rhi::Extent hdTargetExtent_{};
  glm::ivec2 hdShift_{0};
  glm::ivec2 hdFilledShift_{0};
  bool hdTargetFilled_ = false;
  std::vector<MapMarker> markers_;
  std::vector<SpriteTexture> billboardTextures_;
  std::vector<MapBillboard> billboards_;
  std::vector<MapBillboard> groundBillboards_;
  glm::vec2 backgroundSize_{0.0F};
  // The palette rows faded between: fade_ 0 shows fromRow_, 1 toRow_.
  std::uint32_t fromRow_ = 0;
  std::uint32_t toRow_ = 0;
  double fade_ = 1.0;
  float shade_ = 1.0F;
  MapGrade grade_;
  double fadeSeconds_ = 0.0;
  // Per-frame buffers, kept to draw without allocating.
  std::vector<Vertex> vertices_;
  std::vector<Run> runs_;
  bool uploadWarned_ = false;

  // HD scenery's upscaled background (SceneryQuality::Upscaled): one doubled texture per palette
  // variant, used once all are uploaded. The snapshot row's colours as a mix of the variants, so
  // an interrupted fade mixes the upscaled textures alike.
  SceneryQuality quality_ = SceneryQuality::Upscaled;
  std::shared_ptr<const UpscaleCache> upscaleCache_;
  std::vector<TextureId> upscaled_;
  bool upscaledReady_ = false;
  // Where the background's texels fall in upscaled_ (UpscaledScenery::scale and shift).
  std::uint32_t upscaledScale_ = 2;
  float upscaledShift_ = 0.0F;
  // The player's images of the map's background (assets::MapBackgroundReplacement), drawn as the
  // upscaled background whatever the HD scenery options: they are the player's choice.
  std::optional<UpscaledScenery> replacement_;
  std::vector<double> snapshotWeights_;
  // An upscale under way (the last of upscaleWork_) and the cancelled ones still finishing: each
  // thread is joined once its job says it finished, so none blocks the game.
  struct UpscaleJob;
  struct UpscaleWork {
    std::shared_ptr<UpscaleJob> job;
    std::jthread thread;
  };
  std::shared_ptr<UpscaleJob> upscaleJob_;
  std::vector<UpscaleWork> upscaleWork_;
};

} // namespace dwe::render
