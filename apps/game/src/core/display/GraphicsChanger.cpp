#include "GraphicsOptions.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

namespace dwe::app {
namespace {

// What changing one option does to the options in use and the saved settings: the knobs it takes
// back from the automatic quality, or nothing when the value is not one of the option's.
using OptionChange = std::optional<GraphicsKnobs> (*)(const ui::UiValue& value,
                                                     GraphicsOptions& options,
                                                     UserSettings& settings);

GraphicsKnobs knobsOf(std::initializer_list<GraphicsKnob> knobs) {
  GraphicsKnobs set;
  for (const GraphicsKnob knob : knobs) {
    set.set(knobIndex(knob));
  }
  return set;
}

template <bool GraphicsOptions::*Option, std::optional<bool> UserSettings::*Saved,
          GraphicsKnob... Knob>
std::optional<GraphicsKnobs> changeFlag(const ui::UiValue& value, GraphicsOptions& options,
                                        UserSettings& settings) {
  const bool* on = std::get_if<bool>(&value);
  if (on == nullptr) {
    return std::nullopt;
  }
  options.*Option = *on;
  settings.*Saved = *on;
  return knobsOf({Knob...});
}

template <auto Option, std::optional<std::string> UserSettings::*Saved, auto Parse, auto Name,
          GraphicsKnob Knob>
std::optional<GraphicsKnobs> changeNamed(const ui::UiValue& value, GraphicsOptions& options,
                                         UserSettings& settings) {
  const std::string* text = std::get_if<std::string>(&value);
  const auto parsed = text == nullptr ? std::nullopt : Parse(*text);
  if (!parsed) {
    return std::nullopt;
  }
  options.*Option = *parsed;
  settings.*Saved = std::string{Name(*parsed)};
  return knobsOf({Knob});
}

std::optional<GraphicsKnobs> changePreset(const ui::UiValue& value, GraphicsOptions& options,
                                          UserSettings& settings) {
  const std::string* name = std::get_if<std::string>(&value);
  const auto preset = name == nullptr ? std::nullopt : parseGraphicsPreset(*name);
  if (!preset) {
    return std::nullopt;
  }
  const GraphicsKnobs knobs =
      knobsOf({GraphicsKnob::Shadows, GraphicsKnob::EnhancedLighting, GraphicsKnob::VividColors,
               GraphicsKnob::SceneryQuality, GraphicsKnob::Antialiasing,
               GraphicsKnob::TextureFilter, GraphicsKnob::RenderScale});
  options = withPreset(options, *preset, knobs);
  settings.shadows = std::string{shadowModeName(options.shadows)};
  settings.enhancedLighting = options.enhancedLighting;
  settings.vividColors = options.vividColors;
  settings.sceneryQuality = std::string{sceneryQualityName(options.sceneryQuality)};
  settings.antialiasing = options.antialiasing;
  settings.textureFilter = std::string{textureFilterName(options.textureFilter)};
  settings.renderScale = renderScaleName(options.renderScale);
  return knobs;
}

struct OptionRoute {
  std::string_view setting;
  OptionChange change;
};

constexpr auto OptionRoutes = std::to_array<OptionRoute>({
    {ShadowsSetting, &changeNamed<&GraphicsOptions::shadows, &UserSettings::shadows,
                                  &parseShadowMode, &shadowModeName, GraphicsKnob::Shadows>},
    {EnhancedLightingSetting, &changeFlag<&GraphicsOptions::enhancedLighting,
                                          &UserSettings::enhancedLighting,
                                          GraphicsKnob::EnhancedLighting>},
    {VividColorsSetting, &changeFlag<&GraphicsOptions::vividColors, &UserSettings::vividColors,
                                     GraphicsKnob::VividColors>},
    {SceneryQualitySetting,
     &changeNamed<&GraphicsOptions::sceneryQuality, &UserSettings::sceneryQuality,
                  &parseSceneryQuality, &sceneryQualityName, GraphicsKnob::SceneryQuality>},
    {AntialiasingSetting, &changeFlag<&GraphicsOptions::antialiasing, &UserSettings::antialiasing,
                                      GraphicsKnob::Antialiasing>},
    {TextureFilterSetting,
     &changeNamed<&GraphicsOptions::textureFilter, &UserSettings::textureFilter,
                  &parseTextureFilter, &textureFilterName, GraphicsKnob::TextureFilter>},
    {RenderScaleSetting, &changeNamed<&GraphicsOptions::renderScale, &UserSettings::renderScale,
                                      &parseRenderScale, &renderScaleName, GraphicsKnob::RenderScale>},
    {FrameLimitSetting, &changeNamed<&GraphicsOptions::frameLimit, &UserSettings::frameLimit,
                                     &parseFrameLimit, &frameLimitName, GraphicsKnob::FrameLimit>},
    {GraphicsPresetSetting, &changePreset},
    {AutoQualitySetting, &changeFlag<&GraphicsOptions::autoQuality, &UserSettings::autoQuality>},
});

} // namespace

GraphicsChanger::GraphicsChanger(UserSettings& settings,
                                 std::optional<std::filesystem::path> settingsFile,
                                 GraphicsOptions start)
    : settings_{&settings}, settingsFile_{std::move(settingsFile)}, options_{start} {}

bool GraphicsChanger::handle(const ui::UiCommand& command, ui::Ui& ui) {
  const auto route = std::ranges::find(OptionRoutes, std::string_view{command.name},
                                        &OptionRoute::setting);
  if (route == OptionRoutes.end()) {
    return false;
  }
  if (const std::optional<GraphicsKnobs> released = route->change(command.value, options_, *settings_)) {
    automatic_ &= ~*released;
    save();
  }
  publish(ui);
  return true;
}

void GraphicsChanger::publish(ui::Ui& ui) const {
  ui.setSetting(ShadowsSetting, std::string{shadowModeName(options_.shadows)});
  ui.setSetting(EnhancedLightingSetting, options_.enhancedLighting);
  ui.setSetting(VividColorsSetting, options_.vividColors);
  ui.setSetting(SceneryQualitySetting, std::string{sceneryQualityName(options_.sceneryQuality)});
  ui.setSetting(AntialiasingSetting, options_.antialiasing);
  ui.setSetting(TextureFilterSetting, std::string{textureFilterName(options_.textureFilter)});
  ui.setSetting(RenderScaleSetting, renderScaleName(options_.renderScale));
  ui.setSetting(FrameLimitSetting, frameLimitName(options_.frameLimit));
  ui.setSetting(AutoQualitySetting, options_.autoQuality);
  const std::optional<GraphicsPreset> preset = presetOf(options_);
  ui.setSetting(GraphicsPresetSetting,
                std::string{preset ? graphicsPresetName(*preset) : std::string_view{"custom"}});
  // The skins' pictures that may be smoothed (the title's) go through the models' upscaler with it.
  ui.setSmoothPictures(options_.textureFilter == TextureFilter::Upscaled);
}

void GraphicsChanger::applyAutomatic(const GraphicsOptions& tuned, ui::Ui& ui) {
  const auto take = [this](GraphicsKnob knob) { return automatic_.test(knobIndex(knob)); };
  if (take(GraphicsKnob::Shadows)) {
    options_.shadows = tuned.shadows;
  }
  if (take(GraphicsKnob::EnhancedLighting)) {
    options_.enhancedLighting = tuned.enhancedLighting;
  }
  if (take(GraphicsKnob::VividColors)) {
    options_.vividColors = tuned.vividColors;
  }
  if (take(GraphicsKnob::SceneryQuality)) {
    options_.sceneryQuality = tuned.sceneryQuality;
  }
  if (take(GraphicsKnob::Antialiasing)) {
    options_.antialiasing = tuned.antialiasing;
  }
  if (take(GraphicsKnob::TextureFilter)) {
    options_.textureFilter = tuned.textureFilter;
  }
  if (take(GraphicsKnob::RenderScale)) {
    options_.renderScale = tuned.renderScale;
  }
  if (take(GraphicsKnob::FrameLimit)) {
    options_.frameLimit = tuned.frameLimit;
  }
  publish(ui);
}

void GraphicsChanger::save() {
  if (settingsFile_) {
    saveUserSettings(*settingsFile_, *settings_);
  }
}

} // namespace dwe::app
