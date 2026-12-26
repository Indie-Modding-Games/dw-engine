#include "platform/AutoQuality.hpp"

#include <CoreLog.hpp>

#include "play/session/PlaySession.hpp"

namespace dwe::app {

void AutoQuality::tune(const QualityFrame& frame, GraphicsChanger& graphics, ui::Ui& ui,
                       UserSettings& settings, const std::function<void()>& show) {
  tuneSoftware(frame, graphics, ui, settings, show);
  tuneWeak(frame, graphics, ui);
}

void AutoQuality::tuneSoftware(const QualityFrame& frame, GraphicsChanger& graphics, ui::Ui& ui,
                               UserSettings& settings, const std::function<void()>& show) {
  if (!qualityTuner_) {
    return;
  }
  if (!graphics.options().autoQuality || !frame.counts) {
    qualityTuner_->pause();
    return;
  }
  if (map_ != frame.map) {
    map_ = frame.map;
    qualityTuner_->enterMap();
  }
  qualityTuner_->setTargetFps(graphics.options().frameLimit > 0 ? graphics.options().frameLimit
                                                                : SoftwareFrameLimit);
  const auto level = qualityTuner_->frame(frame.seconds, frame.seconds - frame.waited);
  if (!level) {
    return;
  }
  graphics.applyAutomatic(withQuality(graphics.options(), *level, graphics.automatic()), ui);
  settings.maps.flowDefault = qualityStep(*level).flow;
  if (graphics.automatic().test(knobIndex(GraphicsKnob::Weather))) {
    settings.graphics.weatherDefault = qualityStep(*level).weather;
    ui.setSetting(WeatherSetting, settings.graphics.weatherDefault);
  }
  show();
  core::logInfo("game: automatic quality {} (ceiling {}), scale {}%", *level,
                qualityTuner_->ceiling(), graphics.options().renderScale);
}

void AutoQuality::tuneWeak(const QualityFrame& frame, GraphicsChanger& graphics, ui::Ui& ui) {
  if (!weakGpuWatch_) {
    return;
  }
  if (!graphics.options().autoQuality || !graphics.automaticPreset() || !frame.counts) {
    weakGpuWatch_->pause();
    return;
  }
  const auto lighter = lighterPreset(*graphics.automaticPreset());
  if (!lighter || !weakGpuWatch_->frame(frame.seconds - frame.waited)) {
    return;
  }
  graphics.setAutomaticPreset(*lighter);
  graphics.applyAutomatic(withPreset(graphics.options(), *lighter, graphics.automatic()), ui);
  ui.setSetting(GraphicsAutoReasonSetting, std::string{"slow"});
  core::logInfo("game: slow frames on {}: automatic quality {}", gpuName_,
                graphicsPresetName(*lighter));
}

} // namespace dwe::app
