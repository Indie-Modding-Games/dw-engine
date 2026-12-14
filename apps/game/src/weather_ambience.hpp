#pragma once

#include <Audio.hpp>
#include <AudioClip.hpp>
#include <VirtualFileSystem.hpp>
#include <WeatherLook.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>

namespace dwe::game::weather {
struct CustomWeatherKind;
}

namespace dwe::app {

// The weather's sound (an engine improvement): a rain loop whose volume follows the rain, wind
// gusts now and then while it snows or the wind blows, and a storm's thunder a moment after each
// lightning flash. The game pack ships its own (sound/weather, synthesized), which other packs may
// replace; without them the nearest sounds of the base game's banks stand in (a steady hiss of the
// factory's bank, looped with a crossfade, a gust of the frozen area's bank and a long rumble of
// the ancient area's bank). Without any, or without audio, it stays silent. The rain's loop keeps
// playing while its volume follows the rain (audio::Audio::setGain). Gusts are timed by a counter
// of its own and thunder by the strikes the flashes come from (lightningStrike), never the game's
// random numbers.
class WeatherAmbience {
public:
  // `audio` may be null (no sound); both must outlive the ambience.
  WeatherAmbience(audio::Audio* audio, const assets::VirtualFileSystem& files);
  ~WeatherAmbience();
  WeatherAmbience(const WeatherAmbience&) = delete;
  WeatherAmbience& operator=(const WeatherAmbience&) = delete;
  WeatherAmbience(WeatherAmbience&&) = delete;
  WeatherAmbience& operator=(WeatherAmbience&&) = delete;

  // One frame: the look shown, the seconds since the last and the seconds of weather animation
  // (FieldWeather::weatherSeconds, the clock the lightning flashes by).
  void update(const game::weather::WeatherLook& look, double seconds, double weatherSeconds);
  // A pack's custom weather drawn this frame (null for none) and how strong: its sound loops at a
  // volume that follows the strength, like the rain.
  void followCustom(const game::weather::CustomWeatherKind* kind, float strength);
  // Stops every voice.
  void stop();

  // The rain loop's volume for a rain strength, 0 without rain.
  [[nodiscard]] static float rainGain(float rain);

private:
  // The gust and the thunder, each null when the content lacks it, and the thunder's pitch.
  struct Clips {
    std::shared_ptr<const audio::Clip> gust;
    std::shared_ptr<const audio::Clip> thunder;
    float thunderPitch = 0.62F;
  };
  // A looped sound whose volume follows the weather: its clip, its voice and its volume (and, for
  // a custom weather, which sound it is).
  struct Loop {
    std::string sound;
    std::shared_ptr<const audio::Clip> clip;
    std::optional<audio::VoiceId> voice;
    float playing = 0.0F;
  };

  void loadClips();

  audio::Audio* audio_;
  const assets::VirtualFileSystem* files_;
  bool loaded_ = false;
  Clips clips_;
  Loop rain_;
  Loop custom_;
  double gustSeconds_ = 2.0;
  std::uint64_t gusts_ = 0;
  // The weather seconds of the last frame: a thunder sounds once its time is passed.
  std::optional<double> heardUntil_;
};

} // namespace dwe::app
