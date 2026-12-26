#pragma once

#include <AmbienceTypes.hpp>

#include <glm/vec2.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::game::ambience {

enum class AmbienceScene : std::uint8_t {
  Field,
  // Someone speaks, a menu is open or the game is paused: lower, and no animal starts to call.
  Talk,
  Battle,
  // A film, an evolution, a death or a night's sleep.
  Silent,
};

// A wave on its way to the shore the map draws.
struct ComingWave {
  // 1 for the greatest of a sea; a lake's are under a fifth.
  float strength = 0.0F;
  // The pixel of the map's picture where it is heard from.
  glm::vec2 at{};
};
// The waves of the map, on the clock they are drawn with.
struct WavesAhead {
  // The clock's seconds at this frame.
  double now = 0.0;
  // Those that reach the shore after one time of the clock and until another, now or later on.
  std::function<std::vector<ComingWave>(double after, double until)> between;

  explicit operator bool() const { return static_cast<bool>(between); }
};

// What the ambience hears of the game at a frame.
struct AmbienceMoment {
  // Where the player is, in pixels of the map's picture.
  glm::vec2 listener{};
  AmbienceHour hour = AmbienceHour::Day;
  // The weather's rain, snow, wind and storm, each from 0 to 1.
  float rain = 0.0F;
  float snow = 0.0F;
  float wind = 0.0F;
  float storm = 0.0F;
  AmbienceScene scene = AmbienceScene::Field;
  // Empty where the map draws no waves.
  WavesAhead waves;
  // Whether a sprite of the map's objects is on the picture now, by its place in the map's list.
  std::function<bool(std::size_t sprite)> shown;
};

// How much of each hour is in the air, adding up to 1.
using HourShares = std::array<float, AmbienceHourCount>;

// Whether a sound file can play yet. Asking for one that is not loaded starts loading it.
enum class ClipState : std::uint8_t { Loading, Ready, Missing };
using ClipStates = std::function<ClipState(const std::string&)>;

// A loop playing now: the same id from one frame to the next is the same voice.
struct AmbienceLoop {
  std::uint32_t id = 0;
  std::string file;
  float gain = 0.0F;
  float pan = 0.0F;
  float pitch = 1.0F;
};

// An animal's call, from its start to its end.
struct AmbienceCall {
  std::string file;
  float gain = 1.0F;
  float pan = 0.0F;
};

// A sound's gain in some wind.
[[nodiscard]] inline float windGain(const AmbienceSound& sound, float wind) {
  return sound.gain * (1.0F + ((sound.wind - 1.0F) * wind));
}

// One step of a value toward another, at most `step`.
[[nodiscard]] inline float stepToward(float now, float target, float step) {
  return now < target ? (now + step < target ? now + step : target)
                      : (now - step > target ? now - step : target);
}

} // namespace dwe::game::ambience
