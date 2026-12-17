#pragma once

#include <CoreMath.hpp>

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace dwe::app {

// The development views shown instead of the field.
struct DevViewOptions {
  // The model viewer's models turned by this many degrees (--viewer-yaw; 0 shows their fronts, 90
  // a side) under a fixed camera, instead of the camera slowly going round.
  std::optional<float> viewerYaw;
  // The model viewer's view this many world units high whatever the models (--viewer-frame), so
  // that captures of different models share a scale.
  std::optional<float> viewerFrame;
  // Development views instead of the field.
  // The render foundation's test scene (--test-scene), with a texture made and destroyed every
  // frame
  // (--texture-churn, render.md).
  bool testScene = false;
  bool textureChurn = false;
  // Maps shown by app::MapPreviewView (--map): the first, and the others in turn with
  // debug_next_map.
  std::vector<std::string> maps;
  std::optional<glm::vec2> focus;
  // The UI demo (--ui-demo), with this file of virtual gamepad commands.
  bool uiDemo = false;
  bool uiDemoFishing = false;
  bool uiDemoPlayer = false;
  std::optional<std::filesystem::path> uiDemoChart;
  std::optional<std::filesystem::path> uiDemoChartDetail;
  bool uiDemoChartAllRaised = false;
  int uiDemoBagSlots = 0;
  std::optional<std::filesystem::path> virtualGamepad;
  // Characters of the game pack shown by app::ModelViewer (--model-viewer [id...]).
  bool modelViewer = false;
  std::vector<std::string> characters;
};

} // namespace dwe::app
