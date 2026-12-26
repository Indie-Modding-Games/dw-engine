// The music's and the effects' volumes (apps/docs/modules/apps/game.md, «Volume»): the options
// page's rows reach the audio's Music and Effects controls and the user's settings.

#include <Audio.hpp>
#include <AudioOutput.hpp>
#include <OptionId.hpp>
#include <TempFolder.hpp>
#include <Ui.hpp>

#include <doctest/doctest.h>

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

#include "core/settings/UserSettings.hpp"
#include "core/settings/VolumeSetting.hpp"
#include "pause_menu_ui.hpp"

namespace dwe::app {
namespace {

using audio::VolumeControl;

audio::Audio nullAudio() {
  return audio::Audio{std::make_unique<audio::NullOutput>()};
}

} // namespace

TEST_CASE("a volume step's gain is its share squared, the top step the original's level") {
  CHECK(volumeGain(VolumeSteps) == doctest::Approx(1.0F));
  CHECK(volumeGain(5) == doctest::Approx(0.25F));
  CHECK(volumeGain(1) == doctest::Approx(0.01F));
  CHECK(volumeGain(0) == 0.0F);
  CHECK(volumeGain(-3) == 0.0F);
  CHECK(volumeGain(42) == doctest::Approx(1.0F));
  CHECK(volumeStep(std::nullopt) == VolumeSteps);
  CHECK(volumeStep(-1) == 0);
  CHECK(volumeStep(99) == VolumeSteps);
  CHECK(volumeStep(std::nullopt, NatureVolumeDefault) == NatureVolumeDefault);
}

TEST_CASE("the saved volumes reach the audio at start, the full level when none is saved") {
  audio::Audio sound = nullAudio();
  UserSettings defaults;
  const VolumeChanger full{defaults, std::nullopt, sound};
  CHECK(sound.volume(VolumeControl::Music) == doctest::Approx(1.0F));
  CHECK(sound.volume(VolumeControl::Effects) == doctest::Approx(1.0F));
  CHECK(sound.volume(VolumeControl::Nature) == doctest::Approx(volumeGain(NatureVolumeDefault)));

  UserSettings saved;
  saved.sound.musicVolume = 5;
  saved.sound.effectsVolume = 0;
  saved.sound.natureVolume = 0;
  const VolumeChanger changer{saved, std::nullopt, sound};
  CHECK(sound.volume(VolumeControl::Music) == doctest::Approx(0.25F));
  CHECK(sound.volume(VolumeControl::Effects) == 0.0F);
  CHECK(sound.volume(VolumeControl::Nature) == 0.0F);
  // The master stays the original's full level.
  CHECK(sound.volume(VolumeControl::Master) == doctest::Approx(1.0F));
}

TEST_CASE("the options page's volume rows change the audio at once and save the steps") {
  const test_support::TempFolder folder;
  const std::filesystem::path file = folder.path() / "settings.yaml";
  audio::Audio sound = nullAudio();
  UserSettings settings;
  settings.ui.language = "es";
  VolumeChanger changer{settings, file, sound};
  test::MenuUi menu;
  changer.publish(*menu.ui);
  menu.openOptionsTab("sound");
  CHECK(menu.ui->elementText("pause_menu", "music-volume-value") == "10");
  std::ignore = menu.ui->takeCommands();
  // Music one step down, effects confirmed from the top: back to silence.
  REQUIRE(menu.ui->callScript("pause_menu", "adjust",
                              std::vector<std::string>{"", "music-volume", "-1"}));
  REQUIRE(menu.ui->callScript("pause_menu", "adjust",
                              std::vector<std::string>{"", "effects-volume", "1"}));
  REQUIRE(menu.ui->callScript("pause_menu", "adjust",
                              std::vector<std::string>{"", "nature-volume", "-1"}));
  for (const ui::UiCommand& command : menu.ui->takeCommands()) {
    const std::optional<contract::OptionId> option = contract::optionIdOf(command.name);
    REQUIRE(option.has_value());
    if (*option == contract::OptionId::MusicVolume) {
      changer.changeMusic(command.value, *menu.ui);
    } else if (*option == contract::OptionId::NatureVolume) {
      changer.changeNature(command.value, *menu.ui);
    } else {
      CHECK(*option == contract::OptionId::EffectsVolume);
      changer.changeEffects(command.value, *menu.ui);
    }
  }
  CHECK(changer.musicStep() == 9);
  CHECK(changer.effectsStep() == 0);
  CHECK(changer.natureStep() == NatureVolumeDefault - 1);
  CHECK(sound.volume(VolumeControl::Music) == doctest::Approx(0.81F));
  CHECK(sound.volume(VolumeControl::Effects) == 0.0F);
  CHECK(menu.ui->elementText("pause_menu", "music-volume-value") == "9");
  CHECK(menu.ui->elementText("pause_menu", "effects-volume-value") == "0");
  CHECK(loadUserSettings(file).sound.musicVolume == std::optional<int>{9});
  CHECK(loadUserSettings(file).sound.effectsVolume == std::optional<int>{0});
  CHECK(loadUserSettings(file).sound.natureVolume == std::optional<int>{NatureVolumeDefault - 1});

  // Out of range is clamped and another kind of value changes nothing.
  changer.changeMusic(25.0, *menu.ui);
  CHECK(changer.musicStep() == VolumeSteps);
  changer.changeEffects(std::string{"loud"}, *menu.ui);
  CHECK(changer.effectsStep() == 0);
}

TEST_CASE("the reverb starts on, as the original, and its row turns it off and saves it") {
  const test_support::TempFolder folder;
  const std::filesystem::path file = folder.path() / "settings.yaml";
  audio::Audio sound = nullAudio();
  UserSettings settings;
  VolumeChanger changer{settings, file, sound};
  CHECK(changer.reverb());
  CHECK(sound.reverb());
  test::MenuUi menu;
  changer.publish(*menu.ui);
  changer.changeReverb(false, *menu.ui);
  CHECK_FALSE(changer.reverb());
  CHECK_FALSE(sound.reverb());
  CHECK(loadUserSettings(file).sound.reverb == std::optional<bool>{false});
  // A value of another kind changes nothing.
  changer.changeReverb(1.0, *menu.ui);
  CHECK_FALSE(sound.reverb());

  // A saved choice reaches the audio at start.
  audio::Audio other = nullAudio();
  const VolumeChanger restored{settings, std::nullopt, other};
  CHECK_FALSE(other.reverb());
}

} // namespace dwe::app
