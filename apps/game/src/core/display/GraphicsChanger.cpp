#include "core/display/GraphicsChanger.hpp"

#include <CoreLog.hpp>

#include <algorithm>
#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

#include "core/ui/Messages.hpp"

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

template <bool GraphicsOptions::* Option, auto Saved, GraphicsKnob... Knob>
std::optional<GraphicsKnobs> changeFlag(const ui::UiValue& value, GraphicsOptions& options,
                                        UserSettings& settings) {
  const bool* on = std::get_if<bool>(&value);
  if (on == nullptr) {
    return std::nullopt;
  }
  options.*Option = *on;
  settingIn<bool>(settings, Saved) = *on;
  return knobsOf({Knob...});
}

template <auto Option, auto Saved, auto Parse, auto Name, GraphicsKnob Knob>
std::optional<GraphicsKnobs> changeNamed(const ui::UiValue& value, GraphicsOptions& options,
                                         UserSettings& settings) {
  const std::string* text = std::get_if<std::string>(&value);
  const auto parsed = text == nullptr ? std::nullopt : Parse(*text);
  if (!parsed) {
    return std::nullopt;
  }
  options.*Option = *parsed;
  settingIn<std::string>(settings, Saved) = std::string{Name(*parsed)};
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
  settings.graphics.shadows = std::string{shadowModeName(options.shadows)};
  settings.graphics.enhancedLighting = options.enhancedLighting;
  settings.graphics.vividColors = options.vividColors;
  settings.graphics.sceneryQuality = std::string{sceneryQualityName(options.sceneryQuality)};
  settings.graphics.antialiasing = options.antialiasing;
  settings.graphics.textureFilter = std::string{textureFilterName(options.textureFilter)};
  settings.graphics.renderScale = renderScaleName(options.renderScale);
  return knobs;
}

struct OptionRoute {
  contract::OptionId option;
  OptionChange change;
};

constexpr auto OptionRoutes = std::to_array<OptionRoute>({
    {contract::OptionId::Shadows,
     &changeNamed<&GraphicsOptions::shadows, &GraphicsSettings::shadows, &parseShadowMode,
                  &shadowModeName, GraphicsKnob::Shadows>},
    {contract::OptionId::EnhancedLighting,
     &changeFlag<&GraphicsOptions::enhancedLighting, &GraphicsSettings::enhancedLighting,
                 GraphicsKnob::EnhancedLighting>},
    {contract::OptionId::VividColors,
     &changeFlag<&GraphicsOptions::vividColors, &GraphicsSettings::vividColors,
                 GraphicsKnob::VividColors>},
    {contract::OptionId::SceneryQuality,
     &changeNamed<&GraphicsOptions::sceneryQuality, &GraphicsSettings::sceneryQuality,
                  &parseSceneryQuality, &sceneryQualityName, GraphicsKnob::SceneryQuality>},
    {contract::OptionId::Antialiasing,
     &changeFlag<&GraphicsOptions::antialiasing, &GraphicsSettings::antialiasing,
                 GraphicsKnob::Antialiasing>},
    {contract::OptionId::TextureFilter,
     &changeNamed<&GraphicsOptions::textureFilter, &GraphicsSettings::textureFilter,
                  &parseTextureFilter, &textureFilterName, GraphicsKnob::TextureFilter>},
    {contract::OptionId::RenderScale,
     &changeNamed<&GraphicsOptions::renderScale, &GraphicsSettings::renderScale, &parseRenderScale,
                  &renderScaleName, GraphicsKnob::RenderScale>},
    {contract::OptionId::FrameLimit,
     &changeNamed<&GraphicsOptions::frameLimit, &GraphicsSettings::frameLimit, &parseFrameLimit,
                  &frameLimitName, GraphicsKnob::FrameLimit>},
    {contract::OptionId::GraphicsPreset, &changePreset},
    {contract::OptionId::AutoQuality,
     &changeFlag<&GraphicsOptions::autoQuality, &GraphicsSettings::autoQuality>},
});

} // namespace

GraphicsKnobs unchosenKnobs(const UserSettings& settings) {
  GraphicsKnobs knobs;
  const auto unless = [&knobs](bool chosen, GraphicsKnob knob) {
    knobs.set(knobIndex(knob), !chosen);
  };
  unless(settings.graphics.shadows.has_value(), GraphicsKnob::Shadows);
  unless(settings.graphics.enhancedLighting.has_value(), GraphicsKnob::EnhancedLighting);
  unless(settings.graphics.vividColors.has_value(), GraphicsKnob::VividColors);
  unless(settings.graphics.sceneryQuality.has_value(), GraphicsKnob::SceneryQuality);
  unless(settings.graphics.antialiasing.has_value(), GraphicsKnob::Antialiasing);
  unless(settings.graphics.textureFilter.has_value(), GraphicsKnob::TextureFilter);
  unless(settings.graphics.renderScale.has_value(), GraphicsKnob::RenderScale);
  unless(settings.graphics.frameLimit.has_value(), GraphicsKnob::FrameLimit);
  unless(settings.graphics.weather.has_value(), GraphicsKnob::Weather);
  return knobs;
}

GraphicsOptions startGraphicsOptions(const UserSettings& settings) {
  GraphicsOptions options;
  if (settings.graphics.shadows) {
    if (const auto mode = parseShadowMode(*settings.graphics.shadows)) {
      options.shadows = *mode;
    } else {
      core::logWarning(messages::UnknownSavedShadows, *settings.graphics.shadows);
    }
  }
  options.enhancedLighting = settings.graphics.enhancedLighting.value_or(true);
  options.vividColors = settings.graphics.vividColors.value_or(true);
  if (settings.graphics.sceneryQuality) {
    if (const auto quality = parseSceneryQuality(*settings.graphics.sceneryQuality)) {
      options.sceneryQuality = *quality;
    } else {
      core::logWarning(messages::UnknownSavedGraphicsValue, SceneryQualitySetting,
                       *settings.graphics.sceneryQuality);
    }
  }
  options.antialiasing = settings.graphics.antialiasing.value_or(true);
  if (settings.graphics.textureFilter) {
    if (const auto filter = parseTextureFilter(*settings.graphics.textureFilter)) {
      options.textureFilter = *filter;
    } else {
      core::logWarning(messages::UnknownSavedGraphicsValue, TextureFilterSetting,
                       *settings.graphics.textureFilter);
    }
  }
  if (settings.graphics.renderScale) {
    if (const auto scale = parseRenderScale(*settings.graphics.renderScale)) {
      options.renderScale = *scale;
    } else {
      core::logWarning(messages::UnknownSavedGraphicsValue, RenderScaleSetting,
                       *settings.graphics.renderScale);
    }
  }
  if (settings.graphics.frameLimit) {
    if (const auto limit = parseFrameLimit(*settings.graphics.frameLimit)) {
      options.frameLimit = *limit;
    } else {
      core::logWarning(messages::UnknownSavedGraphicsValue, FrameLimitSetting,
                       *settings.graphics.frameLimit);
    }
  }
  options.autoQuality = settings.graphics.autoQuality.value_or(false);
  return options;
}

GraphicsChanger::GraphicsChanger(UserSettings& settings,
                                 std::optional<std::filesystem::path> settingsFile,
                                 GraphicsOptions start)
    : settings_{&settings}, settingsFile_{std::move(settingsFile)}, options_{start} {}

void GraphicsChanger::change(contract::OptionId option, const ui::UiValue& value, ui::Ui& ui) {
  const auto route = std::ranges::find(OptionRoutes, option, &OptionRoute::option);
  if (route == OptionRoutes.end()) {
    return;
  }
  if (const std::optional<GraphicsKnobs> released = route->change(value, options_, *settings_)) {
    automatic_ &= ~*released;
    save();
  }
  publish(ui);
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
