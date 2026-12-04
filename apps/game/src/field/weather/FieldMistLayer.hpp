#pragma once

#include <dwe/rhi/bindless.hpp>

#include <cstdint>
#include <map>
#include <optional>
#include <vector>

#include "field/weather/FieldMist.hpp"
#include "scene_prims.hpp"

namespace dwe::app {

struct FieldCore;

struct FieldMistLayerState {
  // The mist (overworld.c: renderMist): its layers, the original's frames drawn and the time
  // toward the next one, and its textures for this map by palette.
  std::optional<MistPalettesShown> mistShown;
  MistLayers mist;
  std::uint32_t mistFrames = 0;
  double mistSeconds = 0.0;
  std::map<std::int32_t, std::optional<rhi::TextureId>> mistTextures;
};

class FieldMistLayer {
public:
  FieldMistLayer(FieldCore& core, FieldMistLayerState& state) : core_(core), state_(state) {}
  // The mist's palettes this frame (field_mist.hpp), from the story (session::StoryScenes::mistOn);
  // nothing draws no mist.
  void setMist(std::optional<MistPalettesShown> mist) { state_.mistShown = mist; }
  // The mist's frames since the last update and its layers (field_mist.hpp).
  void addMist(std::vector<ScenePrim>& prims, double frameSeconds, bool paused);
  void releaseMistTextures();
  // A map left: the mist's pictures are the map's; its layers carry on (overworld.c keeps them
  // across maps).
  void leaveMap();

private:
  [[nodiscard]] std::optional<rhi::TextureId> mistTexture(std::int32_t palette);
  FieldCore& core_;
  FieldMistLayerState& state_;
};

} // namespace dwe::app
