#pragma once

namespace dwe::app {

// Ends the process once the game is torn down when the sound device's open is still stuck (a sound
// server that never answered): SDL_Quit would wait for that thread forever, and so would the
// process's exit, so the platform is never shut down and the process ends at once with its code.
class StuckAudioExit {
public:
  explicit StuckAudioExit(const int& exitCode) : exitCode_{&exitCode} {}
  StuckAudioExit(const StuckAudioExit&) = delete;
  StuckAudioExit& operator=(const StuckAudioExit&) = delete;
  StuckAudioExit(StuckAudioExit&&) = delete;
  StuckAudioExit& operator=(StuckAudioExit&&) = delete;
  ~StuckAudioExit();

private:
  const int* exitCode_;
};

} // namespace dwe::app
