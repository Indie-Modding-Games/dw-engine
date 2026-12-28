#pragma once

#include <CoreMath.hpp>
#include <MapDocument.hpp>
#include <MapImages.hpp>
#include <MapLayerInstances.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace dwe::render {

class MapCamera;

// A depth-layer sprite to draw this frame: a screen-aligned rectangle of the background at a fixed
// view depth.
struct DepthLayerQuad {
  std::size_t instance = 0;
  std::size_t sprite = 0;
  // Top-left corner and size, in background pixels.
  glm::vec2 position{0.0F};
  glm::vec2 size{0.0F};
  // The plane it occludes from: everything at this view depth or farther is behind it.
  float viewDepth = 0.0F;
  assets::SpriteBlend blend = assets::SpriteBlend::Opaque;
  // Where its corner is in the sprite's picture, and how it went: a sprite the story broke up is
  // drawn row by row of its parts.
  glm::vec2 texel{0.0F};
  const MapLayerPart* part = nullptr;
  bool lying = false;
};

// The animated sprite instances of a map with their place in the original's ordering table
// (overworld.c: calcMapObjectOrder, renderMapOverlays).
class MapDepthLayers : public MapLayerInstances {
public:
  // The original's field runs at 20 frames per second (main.c: gameLoop waits VSync(3)); sprite
  // animations count those frames.
  static constexpr double FramesPerSecond = 20.0;

  MapDepthLayers() = default;

  // Computes every instance's ordering-table entry with the map's camera, and the order they are
  // drawn in.
  MapDepthLayers(const assets::MapObjects& objects, const MapCamera& camera);

  // Advances the animations by real time.
  void update(double seconds);

  // Advances the animations by one original frame.
  void tick();

  // The instances to draw now, from far to near; in one ordering-table entry the instance added
  // last goes first, as the original's AddPrim prepends. Hidden, blank and screen-space (snow)
  // instances are left out. The order is sorted once, so this only refreshes a buffer the layers
  // keep: the reference is valid until the next call.
  [[nodiscard]] const std::vector<DepthLayerQuad>& quads();

  // An instance's ordering-table entry (assets::MapOrder): Nearest-Farthest, BehindEverything or
  // ScreenSpace.
  [[nodiscard]] std::int32_t orderValue(std::size_t instance) const;
  // Puts an instance in another ordering-table entry, as a script's effect does
  // (overworld.c: renderNinjamonEffect).
  void setOrderValue(std::size_t instance, std::int32_t value);

  // The size in background pixels of an instance's first frame that is not blank, as the
  // original centres a sprite on a point (overworld.c: spawnSpriteAtLocation); nothing past the
  // last instance or when every frame is blank.
  [[nodiscard]] std::optional<glm::vec2> spriteSize(std::size_t instance) const;
  // Starts an instance's sprite animation over from its first frame
  // (overworld.c: resetMapObjectAnimation). The original restarts it from the script, before the
  // frame's renderMapOverlays draws the first frame and only then counts it, so the first frame
  // shows for a whole frame: the frame clock starts over with it.
  void restartAnimation(std::size_t instance);

  // Draws only these instances from now on; the rest stay in their places, unseen.
  void keepOnly(std::vector<std::size_t> kept);

private:
  void sortDrawOrder();

  std::vector<assets::MapSprite> sprites_;
  // Every instance when there is none.
  std::optional<std::vector<std::size_t>> kept_;
  // Instance indices from far to near.
  std::vector<std::size_t> drawOrder_;
  std::vector<DepthLayerQuad> quads_;
  double pendingSeconds_ = 0.0;
};

// The ordering-table entry of a sprite's depth point seen by a map camera
// (assets::mapSpriteOrderValue).
std::int32_t mapSpriteOrderValue(const assets::MapSprite& sprite, const MapCamera& camera);

} // namespace dwe::render
