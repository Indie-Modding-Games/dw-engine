#include "VolumeSetting.hpp"

#include <algorithm>
#include <cmath>
#include <utility>
#include <variant>

namespace dwe::app {

float volumeGain(int step) {
  const float share = static_cast<float>(std::clamp(step, 0, VolumeSteps)) / VolumeSteps;
  return share * share;
}

int volumeStep(std::optional<int> saved, int fallback) {
  return std::clamp(saved.value_or(fallback), 0, VolumeSteps);
}

VolumeChanger::VolumeChanger(UserSettings& settings,
                             std::optional<std::filesystem::path> settingsFile, audio::Audio& audio)
    : settings_{&settings}, settingsFile_{std::move(settingsFile)}, audio_{&audio} {
  apply();
}

void VolumeChanger::changeReverb(const ui::UiValue& value, ui::Ui& ui) {
  if (const bool* on = std::get_if<bool>(&value); on != nullptr && *on != reverb()) {
    settings_->sound.reverb = *on;
    apply();
    if (settingsFile_) {
      saveUserSettings(*settingsFile_, *settings_);
    }
  }
  publish(ui);
}

void VolumeChanger::changeStep(std::optional<int>& saved, const ui::UiValue& value, ui::Ui& ui,
                               int fallback) {
  if (const double* number = std::get_if<double>(&value);
      number != nullptr && std::isfinite(*number)) {
    const int step =
        static_cast<int>(std::clamp(std::round(*number), 0.0, static_cast<double>(VolumeSteps)));
    if (step != volumeStep(saved, fallback)) {
      saved = step;
      apply();
      if (settingsFile_) {
        saveUserSettings(*settingsFile_, *settings_);
      }
    }
  }
  publish(ui);
}

void VolumeChanger::publish(ui::UiFrame& ui) const {
  ui.setSetting(MusicVolumeSetting, static_cast<double>(musicStep()));
  ui.setSetting(EffectsVolumeSetting, static_cast<double>(effectsStep()));
  ui.setSetting(NatureVolumeSetting, static_cast<double>(natureStep()));
  ui.setSetting(ReverbSetting, reverb());
}

void VolumeChanger::apply() {
  audio_->setVolume(audio::VolumeControl::Music, volumeGain(musicStep()));
  audio_->setVolume(audio::VolumeControl::Effects, volumeGain(effectsStep()));
  audio_->setVolume(audio::VolumeControl::Nature, volumeGain(natureStep()));
  if (audio_->reverb() != reverb()) {
    audio_->setReverb(reverb());
  }
}

} // namespace dwe::app
