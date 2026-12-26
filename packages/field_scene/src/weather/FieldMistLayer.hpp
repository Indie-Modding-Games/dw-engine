#pragma once

#include <RhiBindless.hpp>
#include <ScenePrims.hpp>

#include <cstdint>
#include <map>
#include <optional>
#include <vector>

#include "weather/FieldMist.hpp"

namespace dwe::app {

struct FieldCore;

// A palette's picture of the mist, and how grey it is (mistGrey).
struct MistPicture {
  std::optional<rhi::TextureId> texture;
  float grey = 0.0F;
  float peak = 0.0F;
};

struct MistDrawn {
  std::vector<ScenePrim> prims;
  // How strongly whoever must stay readable is drawn again over them; only on a finished map,
  // whose mist is drawn before the other primitives.
  float shownOver = 0.0F;
};

struct FieldMistLayerState {
  // The mist (overworld.c: renderMist): its layers, the original's frames drawn and the time
  // toward the next one, and its textures for this map by palette.
  std::optional<MistPalettesShown> mistShown;
  MistLayers mist;
  std::uint32_t mistFrames = 0;
  double mistSeconds = 0.0;
  std::map<std::int32_t, MistPicture> mistTextures;
};

class FieldMistLayer {
public:
  FieldMistLayer(FieldCore& core, FieldMistLayerState& state) : core_(core), state_(state) {}
  // The mist's palettes this frame (field_mist.hpp), from the story (session::StoryScenes::mistOn);
  // nothing draws no mist.
  void setMist(std::optional<MistPalettesShown> mist) { state_.mistShown = mist; }
  // The mist's frames since the last update and its layers (field_mist.hpp).
  [[nodiscard]] MistDrawn advanceMist(double frameSeconds, bool paused);
  void releaseMistTextures();
  // A map left: the mist's pictures are the map's; its layers carry on (overworld.c keeps them
  // across maps).
  void leaveMap();

private:
  [[nodiscard]] MistPicture mistPicture(std::int32_t palette);
  // How much of the shown light is the night's.
  [[nodiscard]] float nightShown() const;
  FieldCore& core_;
  FieldMistLayerState& state_;
};

} // namespace dwe::app
