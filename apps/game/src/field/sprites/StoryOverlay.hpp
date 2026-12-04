#pragma once

#include <dwe/render/map_renderer.hpp>

#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <array>
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "scene_prims.hpp"

namespace dwe::app {

struct FieldCore;
class SceneImages;

// A POLY_FT4 a minigame sorts at a world point's depth: its corners `offsets` original pixels
// from where the point shows (in the quad's order: 0 1 2 and 2 1 3), textured with one palette of
// an indexed image of the packs (texels, `imageSize` the whole image's) and its colour over 0x80;
// drawn opaque, the image's 0x0000 colour left out.
struct PointQuad {
  glm::vec3 point{0.0F};
  std::string image;
  std::size_t palette = 0;
  glm::vec2 imageSize{1.0F};
  std::array<glm::vec2, 4> offsets{};
  std::array<glm::vec2, 4> texels{};
  glm::vec4 color{1.0F};
};
// A GsSPRITE of an image of the packs at a world point, as the original sorts one into the ordering
// table at the point's depth: its centre `lift` original pixels above where the point shows, `side`
// original pixels wide and high times `scale`; the texels with STP add, the others are opaque (the
// sprite's semi-transparency bit, mode 1).
struct StorySprite {
  glm::vec3 point{0.0F};
  // An indexed image of the packs and the palette it is drawn with (SceneImages::stpSceneImage).
  std::string image;
  std::size_t palette = 0;
  glm::vec2 imageSize{1.0F};
  glm::vec2 texel{0.0F};
  glm::vec2 side{0.0F};
  float scale = 1.0F;
  float lift = 0.0F;
};

struct StoryOverlayState {
  std::vector<render::MapMarker> extraMarkers;
  std::vector<StorySprite> storySprites;
  std::vector<ScenePrim> storyScreenPrims;
  std::vector<ScenePrim> minigamePrims;
  std::vector<PointQuad> pointQuads;
};

class StoryOverlay {
public:
  StoryOverlay(FieldCore& core, SceneImages& sceneImages, StoryOverlayState& state)
      : core_(core), sceneImages_(sceneImages), state_(state) {}
  // More markers to draw with the click-to-move target's, until replaced (the fishing's bobber).
  void setExtraMarkers(std::vector<render::MapMarker> markers) {
    state_.extraMarkers = std::move(markers);
  }
  // Screen sprites the story hangs at world points until replaced (the mood bubble:
  // field_story_props.hpp).
  void setStorySprites(std::vector<StorySprite> sprites) {
    state_.storySprites = std::move(sprites);
  }
  // Primitives the story draws over the whole field picture, in front of everything the map draws
  // and behind the interface, until replaced (the shake's red square: field_story_props.hpp).
  void setStoryScreenPrims(std::vector<ScenePrim> prims) {
    state_.storyScreenPrims = std::move(prims);
  }
  // A minigame's primitives in the scene, until replaced (the fishing's line and sea serpent).
  void setMinigamePrims(std::vector<ScenePrim> prims) { state_.minigamePrims = std::move(prims); }
  // A minigame's quads at world points, until replaced (the curling's aim line).
  void setPointQuads(std::vector<PointQuad> quads) { state_.pointQuads = std::move(quads); }
  void addStorySprites(std::vector<ScenePrim>& prims);
  void addPointQuads(std::vector<ScenePrim>& prims);

private:
  FieldCore& core_;
  SceneImages& sceneImages_;
  StoryOverlayState& state_;
};

} // namespace dwe::app
