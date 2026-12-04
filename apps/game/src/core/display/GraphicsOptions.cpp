#include "GraphicsOptions.hpp"

#include <dwe/core/log.hpp>

#include <ranges>
#include <string>
#include <utility>
#include <variant>

#include "core/ui/Messages.hpp"

namespace dwe::app {

namespace {

constexpr std::string_view ShadowsOff = "off";
constexpr std::string_view ShadowsRound = "round";
constexpr std::string_view ShadowsSun = "sun";

constexpr std::string_view QualitySmooth = "smooth";
constexpr std::string_view QualityUpscaled = "upscaled";
constexpr std::string_view FilterNearest = "nearest";

std::optional<bool> onOff(std::string_view value) {
  if (value == "on") {
    return true;
  }
  if (value == "off") {
    return false;
  }
  return std::nullopt;
}

} // namespace

std::optional<ShadowMode> parseShadowMode(std::string_view name) {
  if (name == ShadowsOff) {
    return ShadowMode::Off;
  }
  if (name == ShadowsRound) {
    return ShadowMode::Round;
  }
  if (name == ShadowsSun) {
    return ShadowMode::Sun;
  }
  return std::nullopt;
}

std::string_view shadowModeName(ShadowMode mode) {
  switch (mode) {
  case ShadowMode::Off:
    return ShadowsOff;
  case ShadowMode::Round:
    return ShadowsRound;
  case ShadowMode::Sun:
    return ShadowsSun;
  }
  return ShadowsSun;
}

std::optional<SceneryQuality> parseSceneryQuality(std::string_view name) {
  if (name == QualitySmooth) {
    return SceneryQuality::Smooth;
  }
  if (name == QualityUpscaled) {
    return SceneryQuality::Upscaled;
  }
  return std::nullopt;
}

std::string_view sceneryQualityName(SceneryQuality quality) {
  return quality == SceneryQuality::Smooth ? QualitySmooth : QualityUpscaled;
}

render::TextureFilter renderTextureFilter(TextureFilter filter) {
  switch (filter) {
  case TextureFilter::Nearest:
    return render::TextureFilter::Nearest;
  case TextureFilter::Smooth:
    return render::TextureFilter::Smooth;
  case TextureFilter::Upscaled:
    return render::TextureFilter::Upscaled;
  }
  return render::TextureFilter::Upscaled;
}

void applyTextureFilter(render::ModelRenderer& models, const GraphicsOptions& options) {
  models.setTextureFilter(renderTextureFilter(options.textureFilter));
}

void prepareModels(render::ModelRenderer& models, const GraphicsOptions& options,
                   std::shared_ptr<const render::UpscaleCache> cache) {
  models.setUpscaleCache(std::move(cache));
  applyTextureFilter(models, options);
}

std::optional<TextureFilter> parseTextureFilter(std::string_view name) {
  if (name == FilterNearest) {
    return TextureFilter::Nearest;
  }
  if (name == QualitySmooth) {
    return TextureFilter::Smooth;
  }
  if (name == QualityUpscaled) {
    return TextureFilter::Upscaled;
  }
  return std::nullopt;
}

std::string_view textureFilterName(TextureFilter filter) {
  switch (filter) {
  case TextureFilter::Nearest:
    return FilterNearest;
  case TextureFilter::Smooth:
    return QualitySmooth;
  case TextureFilter::Upscaled:
    return QualityUpscaled;
  }
  return QualityUpscaled;
}

std::optional<int> parseRenderScale(std::string_view name) {
  for (const int percent : {100, 75, 50}) {
    if (name == renderScaleName(percent)) {
      return percent;
    }
  }
  return std::nullopt;
}

std::string renderScaleName(int percent) {
  return std::to_string(percent);
}

std::optional<int> parseFrameLimit(std::string_view name) {
  if (name == "off") {
    return 0;
  }
  for (const int fps : {30, 60}) {
    if (name == frameLimitName(fps)) {
      return fps;
    }
  }
  return std::nullopt;
}

std::string frameLimitName(int framesPerSecond) {
  return framesPerSecond > 0 ? std::to_string(framesPerSecond) : std::string{"off"};
}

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

GraphicsOptions potatoGraphicsOptions() {
  GraphicsOptions options;
  options.shadows = ShadowMode::Off;
  options.enhancedLighting = false;
  options.vividColors = false;
  options.sceneryQuality = SceneryQuality::Smooth;
  options.antialiasing = false;
  options.textureFilter = TextureFilter::Nearest;
  return options;
}

std::optional<GraphicsOptions> withGraphicsFlag(GraphicsOptions options, std::string_view text) {
  for (const auto part : std::views::split(text, ',')) {
    const std::string_view item{part};
    const std::size_t equals = item.find('=');
    if (equals == std::string_view::npos) {
      return std::nullopt;
    }
    const std::string_view key = item.substr(0, equals);
    const std::string_view value = item.substr(equals + 1);
    if (key == "shadows") {
      const auto mode = parseShadowMode(value);
      if (!mode) {
        return std::nullopt;
      }
      options.shadows = *mode;
    } else if (key == "lighting" && onOff(value)) {
      options.enhancedLighting = *onOff(value);
    } else if (key == "colors" && onOff(value)) {
      options.vividColors = *onOff(value);
    } else if (key == "scenery" && parseSceneryQuality(value)) {
      options.sceneryQuality = *parseSceneryQuality(value);
    } else if (key == "aa" && onOff(value)) {
      options.antialiasing = *onOff(value);
    } else if (key == "textures" && parseTextureFilter(value)) {
      options.textureFilter = *parseTextureFilter(value);
    } else if (key == "scale" && parseRenderScale(value)) {
      options.renderScale = *parseRenderScale(value);
    } else if (key == "fps" && parseFrameLimit(value)) {
      options.frameLimit = *parseFrameLimit(value);
    } else if (key == "auto" && onOff(value)) {
      options.autoQuality = *onOff(value);
    } else {
      return std::nullopt;
    }
  }
  return options;
}

} // namespace dwe::app
