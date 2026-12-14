// The weather's sound (apps/docs/modules/game/weather.md, «Sound» and «Presentation»).

#include <AssetsSound.hpp>

#include <doctest/doctest.h>

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "weather_ambience.hpp"

using dwe::app::WeatherAmbience;

TEST_CASE("the rain loop's volume follows the rain without steps") {
  CHECK(WeatherAmbience::rainGain(0.0F) == doctest::Approx(0.0F));
  CHECK(WeatherAmbience::rainGain(-1.0F) == doctest::Approx(0.0F));
  const float light = WeatherAmbience::rainGain(0.1F);
  const float lighter = WeatherAmbience::rainGain(0.05F);
  CHECK(light > 0.0F);
  CHECK(lighter > 0.0F);
  CHECK(lighter < light);
  CHECK(WeatherAmbience::rainGain(0.5F) == doctest::Approx(WeatherAmbience::rainGain(1.0F) / 2.0F));
  CHECK(WeatherAmbience::rainGain(3.0F) == doctest::Approx(WeatherAmbience::rainGain(1.0F)));
}

TEST_CASE("the game pack's own weather sounds decode, the rain long enough to loop") {
  for (const std::string name : {"rain", "wind", "thunder"}) {
    std::ifstream file{std::filesystem::path{DWE_GAME_PACK} / "sound" / "weather" / (name + ".wav"),
                       std::ios::binary};
    REQUIRE(file);
    const std::vector<char> raw{std::istreambuf_iterator<char>{file}, {}};
    std::vector<std::byte> bytes(raw.size());
    for (std::size_t i = 0; i < raw.size(); ++i) {
      bytes[i] = static_cast<std::byte>(raw[i]);
    }
    const auto sound = dwe::assets::decodeWav(bytes);
    REQUIRE_MESSAGE(sound.has_value(), name);
    CHECK(sound->channels == 1);
    CHECK(sound->sampleRate == 22050);
    CHECK(sound->pcm.size() > 22050U * 3U);
  }
}
