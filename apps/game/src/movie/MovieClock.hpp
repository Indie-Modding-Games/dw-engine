#pragma once

#include <Audio.hpp>
#include <VirtualFileSystem.hpp>

#include <cstdint>
#include <optional>
#include <string>

namespace dwe::app {

// A movie's clock: its sound's position while the sound plays, game time before it starts and once
// it has ended or failed.
class MovieClock {
public:
  explicit MovieClock(audio::Audio& sound) : sound_(&sound) {}

  // The clock back at zero and the movie's sound playing, when the movie has one that plays.
  void start(const assets::VirtualFileSystem& files, const std::string& file);
  // Moves the clock by a frame of game time and returns where it stands.
  double advance(double frameSeconds, const std::string& file);
  [[nodiscard]] double seconds() const { return clock_; }
  [[nodiscard]] bool voiced() const { return voice_.has_value(); }
  void stop();

private:
  [[nodiscard]] double after(double frameSeconds) const;
  void logDrift(const std::string& file);

  audio::Audio* sound_;
  std::optional<audio::VoiceId> voice_;
  std::uint32_t soundRate_ = 0;
  double clock_ = 0.0;
  // Game time since the start, and the drift last logged.
  double elapsed_ = 0.0;
  double loggedDrift_ = 0.0;
};

} // namespace dwe::app
