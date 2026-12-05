#include <optional>
#include <string_view>

#include "core/display/GraphicsChanger.hpp"

namespace dwe::app {

std::optional<GraphicsPreset> parseGraphicsPreset(std::string_view name) {
  if (name == "performance") {
    return GraphicsPreset::Performance;
  }
  if (name == "balanced") {
    return GraphicsPreset::Balanced;
  }
  if (name == "quality") {
    return GraphicsPreset::Quality;
  }
  return std::nullopt;
}

std::string_view graphicsPresetName(GraphicsPreset preset) {
  switch (preset) {
  case GraphicsPreset::Performance:
    return "performance";
  case GraphicsPreset::Balanced:
    return "balanced";
  case GraphicsPreset::Quality:
    return "quality";
  }
  return "quality";
}

std::optional<GraphicsPreset> lighterPreset(GraphicsPreset preset) {
  switch (preset) {
  case GraphicsPreset::Quality:
    return GraphicsPreset::Balanced;
  case GraphicsPreset::Balanced:
    return GraphicsPreset::Performance;
  case GraphicsPreset::Performance:
    return std::nullopt;
  }
  return std::nullopt;
}

namespace {

GraphicsOptions presetLook(GraphicsPreset preset) {
  switch (preset) {
  case GraphicsPreset::Performance:
    return GraphicsOptions{.shadows = ShadowMode::Off,
                           .enhancedLighting = false,
                           .vividColors = false,
                           .sceneryQuality = SceneryQuality::Smooth,
                           .antialiasing = false,
                           .textureFilter = TextureFilter::Nearest,
                           .renderScale = 75,
                           .frameLimit = 0,
                           .autoQuality = false};
  case GraphicsPreset::Balanced:
    return GraphicsOptions{.shadows = ShadowMode::Round,
                           .enhancedLighting = true,
                           .vividColors = true,
                           .sceneryQuality = SceneryQuality::Smooth,
                           .antialiasing = false,
                           .textureFilter = TextureFilter::Smooth,
                           .renderScale = 100,
                           .frameLimit = 0,
                           .autoQuality = false};
  case GraphicsPreset::Quality:
    break;
  }
  return GraphicsOptions{};
}

} // namespace

GraphicsOptions withPreset(GraphicsOptions options, GraphicsPreset preset, GraphicsKnobs knobs) {
  const GraphicsOptions look = presetLook(preset);
  const auto on = [&knobs](GraphicsKnob knob) { return knobs.test(knobIndex(knob)); };
  if (on(GraphicsKnob::Shadows)) {
    options.shadows = look.shadows;
  }
  if (on(GraphicsKnob::EnhancedLighting)) {
    options.enhancedLighting = look.enhancedLighting;
  }
  if (on(GraphicsKnob::VividColors)) {
    options.vividColors = look.vividColors;
  }
  if (on(GraphicsKnob::SceneryQuality)) {
    options.sceneryQuality = look.sceneryQuality;
  }
  if (on(GraphicsKnob::Antialiasing)) {
    options.antialiasing = look.antialiasing;
  }
  if (on(GraphicsKnob::TextureFilter)) {
    options.textureFilter = look.textureFilter;
  }
  if (on(GraphicsKnob::RenderScale)) {
    options.renderScale = look.renderScale;
  }
  return options;
}

std::optional<GraphicsPreset> presetOf(const GraphicsOptions& options) {
  for (const GraphicsPreset preset :
       {GraphicsPreset::Quality, GraphicsPreset::Balanced, GraphicsPreset::Performance}) {
    GraphicsOptions look = presetLook(preset);
    look.frameLimit = options.frameLimit;
    look.autoQuality = options.autoQuality;
    if (look == options) {
      return preset;
    }
  }
  return std::nullopt;
}

} // namespace dwe::app
