#pragma once

#include <Audio.hpp>
#include <OptionId.hpp>
#include <Ui.hpp>

#include <filesystem>
#include <optional>
#include <string_view>

#include "core/settings/UserSettings.hpp"

namespace dwe::app {

// The music's, the effects' and the nature's volumes (an engine addition;
// apps/docs/modules/apps/game.md, «Volume»): the original has no sound option and plays everything
// at the sound library's full level (sound.c: initializeMusic, SsSetMVol(127, 127)). Each is a UI
// setting and the command, with the same name, that the options page sends: a step from 0 (silent)
// to VolumeSteps (the full level, the default), saved with the user's settings and applied to the
// audio's Music and Effects controls at once. The movies' sound plays on the Music bus, so it
// follows the music's volume.
inline constexpr std::string_view MusicVolumeSetting =
    contract::optionName(contract::OptionId::MusicVolume);
inline constexpr std::string_view EffectsVolumeSetting =
    contract::optionName(contract::OptionId::EffectsVolume);
inline constexpr std::string_view NatureVolumeSetting =
    contract::optionName(contract::OptionId::NatureVolume);
inline constexpr int VolumeSteps = 10;
// The nature's default step, under the music's (apps/docs/modules/game/ambience.md, «Level»).
inline constexpr int NatureVolumeDefault = 7;
// The sound chip's reverb (apps/docs/architecture/audio.md, "Reverb"): on by default, as the
// original turns it on at boot (sound.c: initializeMusic); off plays every voice dry. A UI setting
// and its command, saved with the user's settings and applied to the audio at once.
inline constexpr std::string_view ReverbSetting = contract::optionName(contract::OptionId::Reverb);

// A step's gain, from 0 to 1: the square of its share of VolumeSteps, so the steps sound evenly
// spaced (half the steps is about 12 dB down) instead of crowding at the top. Steps outside
// [0, VolumeSteps] are clamped.
[[nodiscard]] float volumeGain(int step);

// A saved step, clamped to [0, VolumeSteps], or the default when none is saved.
[[nodiscard]] int volumeStep(std::optional<int> saved, int fallback = VolumeSteps);

// Applies the volumes and the reverb to the audio, changes them while the game runs and saves them
// with the other settings (settings.yaml).
class VolumeChanger {
public:
  // Applies the saved volumes to the audio. settingsFile is where the choices are saved; nothing
  // for runs that must not touch the user's settings (autotests). The settings and the audio must
  // outlive the changer.
  VolumeChanger(UserSettings& settings, std::optional<std::filesystem::path> settingsFile,
                audio::Audio& audio);

  [[nodiscard]] int musicStep() const { return volumeStep(settings_->sound.musicVolume); }
  [[nodiscard]] int effectsStep() const { return volumeStep(settings_->sound.effectsVolume); }
  [[nodiscard]] int natureStep() const {
    return volumeStep(settings_->sound.natureVolume, NatureVolumeDefault);
  }
  [[nodiscard]] bool reverb() const { return settings_->sound.reverb.value_or(true); }

  // The reverb takes a boolean, a volume a number rounded to a step and clamped; a value of another
  // kind changes nothing. Each publishes what is in use either way.
  void changeReverb(const ui::UiValue& value, ui::Ui& ui);
  void changeMusic(const ui::UiValue& value, ui::Ui& ui) {
    changeStep(settings_->sound.musicVolume, value, ui);
  }
  void changeEffects(const ui::UiValue& value, ui::Ui& ui) {
    changeStep(settings_->sound.effectsVolume, value, ui);
  }
  void changeNature(const ui::UiValue& value, ui::Ui& ui) {
    changeStep(settings_->sound.natureVolume, value, ui, NatureVolumeDefault);
  }
  // Publishes the steps and the reverb.
  void publish(ui::UiFrame& ui) const;

private:
  void changeStep(std::optional<int>& saved, const ui::UiValue& value, ui::Ui& ui,
                  int fallback = VolumeSteps);
  void apply();

  UserSettings* settings_;
  std::optional<std::filesystem::path> settingsFile_;
  audio::Audio* audio_;
};

} // namespace dwe::app
