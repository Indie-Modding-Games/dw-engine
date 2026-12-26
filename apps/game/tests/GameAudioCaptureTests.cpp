#include <AssetsSound.hpp>
#include <Audio.hpp>
#include <AudioClip.hpp>
#include <TempFolder.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <vector>

#include "game_audio.hpp"

TEST_CASE("the captured mix is a WAV as long as the game's time, with what played in it") {
  const dwe::test_support::TempFolder folder;
  const std::filesystem::path path = folder.path() / "mix.wav";
  {
    auto audio = dwe::app::openGameAudio(path);
    auto clip = std::make_shared<dwe::audio::Clip>();
    clip->sampleRate = 48000;
    clip->channels = 1;
    clip->pcm.assign(48000, 8000);
    REQUIRE(audio.play({.clip = clip}).has_value());
    for (int frame = 0; frame < 120; ++frame) {
      audio.update(1.0 / 60.0);
    }
  }
  std::ifstream file{path, std::ios::binary};
  const std::vector<char> raw{std::istreambuf_iterator<char>{file}, {}};
  std::vector<std::byte> bytes(raw.size());
  std::ranges::transform(raw, bytes.begin(), [](char c) { return static_cast<std::byte>(c); });
  const auto sound = dwe::assets::decodeWav(bytes);
  REQUIRE(sound);
  CHECK(sound->sampleRate == 48000);
  CHECK(sound->channels == 2);
  CHECK(sound->pcm.size() == 2U * 2U * 48000U);
  CHECK(std::abs(sound->pcm[48000]) > 1000);
  CHECK(sound->pcm.back() == 0);
}
