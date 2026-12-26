#include <AmbienceMoment.hpp>
#include <AssetsSound.hpp>
#include <Audio.hpp>
#include <AudioOutput.hpp>
#include <StandInBasePacks.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <span>
#include <string>
#include <thread>
#include <vector>

#include "ambience/ClipLoader.hpp"
#include "ambience/NatureAmbience.hpp"

using dwe::app::ClipLoader;
using dwe::app::NatureAmbience;
using dwe::audio::VolumeControl;
using dwe::game::ambience::AmbienceMoment;
using dwe::game::ambience::AmbienceScene;
using dwe::game::ambience::ClipState;
using dwe::game::ambience::ComingWave;

namespace {

constexpr double Frame = 1.0 / 60.0;
constexpr glm::vec2 Background{640.0F, 480.0F};

// The game pack's sounds, on a map whose waterfall is at the right of its picture, which has twice
// the pixels of its background.
class NatureRig {
public:
  explicit NatureRig(std::uint64_t seed = 5)
      : packs{DWE_GAME_PACK,
              {{"map/fall/ambience.yaml",
                "picture: [1280, 960]\nambience: {bed: forest, animals: [], sources: [{sound: "
                "waterfall, at: [1000, 480], radius: 600}]}\n"},
               {"map/bad/ambience.yaml", "picture: 3\n"},
               {"map/addon/fall/ambience.yaml",
                "picture: [1280, 960]\nambience: {bed: forest, animals: []}\n"},
               {"map/gone/ambience.yaml",
                "picture: [1280, 960]\nambience: {bed: none, animals: [], sources: [{sound: "
                "no_such_sound, at: [0, 0], radius: 600}]}\n"}}},
        audio{std::make_unique<dwe::audio::NullOutput>()}, nature{&audio, packs.files(), seed} {}

  void frame(const std::string& map) {
    nature.update(map, Frame, moment, Background);
    audio.update(Frame);
  }

  // Frames until the loader has given the ambience `voices` voices, at most ten seconds.
  bool reaches(const std::string& map, std::size_t voices) {
    const auto end = std::chrono::steady_clock::now() + std::chrono::seconds{10};
    while (std::chrono::steady_clock::now() < end) {
      frame(map);
      if (nature.voiceCount() == voices) {
        return true;
      }
      std::this_thread::sleep_for(std::chrono::milliseconds{1});
    }
    return false;
  }

  dwe::test_support::StandInBasePacks packs;
  dwe::audio::Audio audio;
  NatureAmbience nature;
  AmbienceMoment moment;
};

dwe::core::Result<dwe::assets::Sound> decoded(const std::filesystem::path& path) {
  std::ifstream file{path, std::ios::binary};
  const std::vector<char> raw{std::istreambuf_iterator<char>{file}, {}};
  return dwe::assets::decodeOpus(std::as_bytes(std::span{raw}));
}

} // namespace

TEST_CASE("the nature sound plays the bed and the places of a map and stops where there is none") {
  NatureRig rig;
  rig.moment.listener = {500.0F, 240.0F};
  CHECK(rig.reaches("fall", 2));
  CHECK(rig.nature.clipCount() == 2);
  for (int i = 0; i < 60 * 3; ++i) {
    rig.frame("nowhere");
  }
  CHECK(rig.nature.voiceCount() == 0);
  for (int i = 0; i < 60 * 7; ++i) {
    rig.frame("nowhere");
  }
  CHECK(rig.nature.clipCount() == 0);
}

TEST_CASE("the player's place counts in the picture's pixels") {
  NatureRig rig;
  // 150 pixels of the background are 300 of the picture: out of the waterfall's reach here.
  rig.moment.listener = {150.0F, 240.0F};
  CHECK(rig.reaches("fall", 1));
  for (int i = 0; i < 60; ++i) {
    rig.frame("fall");
  }
  CHECK(rig.nature.voiceCount() == 1);
  rig.moment.listener = {250.0F, 240.0F};
  CHECK(rig.reaches("fall", 2));
}

TEST_CASE("at volume zero nothing is loaded nor played") {
  for (const VolumeControl control : {VolumeControl::Nature, VolumeControl::Master}) {
    NatureRig rig;
    rig.moment.listener = {500.0F, 240.0F};
    rig.audio.setVolume(control, 0.0F);
    for (int i = 0; i < 60; ++i) {
      rig.frame("fall");
    }
    CHECK(rig.nature.voiceCount() == 0);
    CHECK(rig.nature.clipCount() == 0);
    rig.audio.setVolume(control, 1.0F);
    CHECK(rig.reaches("fall", 2));
    rig.audio.setVolume(control, 0.0F);
    rig.frame("fall");
    CHECK(rig.nature.voiceCount() == 0);
    CHECK(rig.nature.clipCount() == 0);
  }
}

TEST_CASE("with the island's sounds off, only the maps of a pack sound") {
  NatureRig rig;
  rig.moment.listener = {500.0F, 240.0F};
  CHECK(rig.reaches("fall", 2));
  for (int i = 0; i < 60; ++i) {
    rig.frame("fall");
  }
  rig.nature.setIslandMaps(false);
  rig.frame("fall");
  // They fade out, not cut.
  CHECK(rig.nature.voiceCount() == 2);
  CHECK(rig.reaches("fall", 0));
  CHECK(rig.reaches("addon:fall", 1));
  rig.nature.setIslandMaps(true);
  CHECK(rig.reaches("fall", 2));
}

TEST_CASE("a drawn wave sounds from its place on the picture") {
  NatureRig rig;
  // Beside the player on the background; the same pixels of the picture would be out of reach.
  rig.moment.listener = {600.0F, 440.0F};
  rig.moment.waves.between = [](double after, double until) {
    return std::vector<ComingWave>(until > after ? 1 : 0,
                                   {.strength = 0.9F, .at = {600.0F, 440.0F}});
  };
  const auto end = std::chrono::steady_clock::now() + std::chrono::seconds{10};
  while (std::chrono::steady_clock::now() < end && rig.nature.callCount() == 0) {
    rig.moment.waves.now += Frame;
    rig.frame("addon:fall");
    std::this_thread::sleep_for(std::chrono::milliseconds{1});
  }
  CHECK(rig.nature.callCount() > 0);
}

TEST_CASE("without audio, a file or a sound of that name the map is just silent") {
  NatureRig rig;
  NatureAmbience mute{nullptr, rig.packs.files(), 1};
  mute.update("fall", Frame, rig.moment, Background);
  CHECK(mute.clipCount() == 0);
  for (const std::string map : {"bad", "gone", "nowhere"}) {
    for (int i = 0; i < 30; ++i) {
      rig.frame(map);
    }
    CHECK(rig.nature.voiceCount() == 0);
  }
}

TEST_CASE("the clip loader answers for sounds that are there and that are not") {
  const dwe::test_support::StandInBasePacks packs{DWE_GAME_PACK,
                                                  {{"sound/broken.ogg", "not an ogg"}}};
  ClipLoader clips{packs.files()};
  CHECK(clips.state("sound/none") == ClipState::Missing);
  CHECK(clips.state("sound/nature/stream") == ClipState::Loading);
  CHECK(clips.clip("sound/nature/stream") == nullptr);
  CHECK(clips.state("sound/broken") == ClipState::Loading);
  const auto end = std::chrono::steady_clock::now() + std::chrono::seconds{10};
  while (std::chrono::steady_clock::now() < end &&
         (clips.state("sound/nature/stream") == ClipState::Loading ||
          clips.state("sound/broken") == ClipState::Loading)) {
    clips.update(0.0);
    std::this_thread::sleep_for(std::chrono::milliseconds{1});
  }
  CHECK(clips.state("sound/nature/stream") == ClipState::Ready);
  REQUIRE(clips.clip("sound/nature/stream") != nullptr);
  CHECK(clips.clip("sound/nature/stream")->loop.has_value());
  CHECK(clips.state("sound/broken") == ClipState::Missing);
  clips.update(5.0);
  CHECK(clips.clip("sound/nature/stream") != nullptr);
  clips.update(5.0);
  CHECK(clips.clip("sound/nature/stream") == nullptr);
}

TEST_CASE("a loader that goes away with work left does not wait for all of it") {
  const dwe::test_support::StandInBasePacks packs{DWE_GAME_PACK};
  ClipLoader clips{packs.files()};
  for (const std::string name : {"forest_day", "forest_night", "waves", "cave", "stream"}) {
    CHECK(clips.state("sound/nature/" + name) == ClipState::Loading);
  }
}

TEST_CASE("the game's nature loops join their end to their start without a click") {
  int loops = 0;
  for (const auto& entry : std::filesystem::recursive_directory_iterator{
           std::filesystem::path{DWE_GAME_PACK} / "sound" / "nature"}) {
    if (entry.path().extension() != ".ogg") {
      continue;
    }
    const std::string name = entry.path().stem().string();
    const auto sound = decoded(entry.path());
    REQUIRE_MESSAGE(sound, name);
    CHECK(sound->sampleRate == 48000);
    if (entry.path().parent_path().filename() == "calls") {
      CHECK_FALSE(sound->loop.has_value());
      continue;
    }
    REQUIRE_MESSAGE(sound->loop.has_value(), name);
    ++loops;
    const std::size_t channels = sound->channels;
    const std::size_t start = sound->loop->start;
    const std::size_t end = start + sound->loop->length;
    REQUIRE(end <= sound->pcm.size() / channels);
    // The sound as it plays, `back` frames before the join to `back` after it.
    const auto at = [&](std::size_t frame, std::size_t channel) {
      const std::size_t played = frame < end ? frame : start + (frame - end);
      return static_cast<int>(sound->pcm[(played * channels) + channel]);
    };
    for (std::size_t channel = 0; channel < channels; ++channel) {
      // A click is a bend the sound does not have around it.
      const auto bend = [&](std::size_t frame) {
        return std::abs(at(frame + 1, channel) - (2 * at(frame, channel)) + at(frame - 1, channel));
      };
      int usual = 0;
      for (std::size_t back = 4; back < 4800; ++back) {
        usual = std::max({usual, bend(end - back), bend(end + back)});
      }
      int join = 0;
      for (std::size_t frame = end - 2; frame < end + 2; ++frame) {
        join = std::max(join, bend(frame));
      }
      MESSAGE(name, " channel ", channel, ": bend at the join ", join,
              ", most in the 0.1 s beside it ", usual);
      CHECK_MESSAGE(join <= std::max(usual * 3 / 2, 100), name);
    }
  }
  CHECK(loops == 76);
}
