#pragma once

#include <AssetsMusic.hpp>
#include <AudioMixing.hpp>
#include <AudioOutput.hpp>
#include <AudioVoice.hpp>
#include <CoreError.hpp>
#include <SoundFont.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "orders/MixControls.hpp"
#include "orders/MusicHold.hpp"
#include "voices/VoiceBook.hpp"

namespace dwe::audio {

struct AudioShared;

// A song to play on the Music bus.
struct MusicRequest {
  std::shared_ptr<SoundFont> font;
  std::shared_ptr<const assets::Song> song;
  // Whether it loops or stops at its end (sound.c: seqPlay).
  bool loops = true;
  // From 0 to 1 (values outside are clamped), before the volumes of the bus.
  float gain = 1.0F;
};

// The game thread's side of the audio: it asks for voices and volumes, and the mixer applies them
// on the audio thread. Orders take effect together at the next update, in the order they were
// given. The game never waits on the audio thread.
class Audio {
public:
  // Starts output pulling from a new mixer, with every volume at 1.
  explicit Audio(std::unique_ptr<Output> output);
  Audio(Audio&&) noexcept;
  // Not assignable: assigning would release the old mixer while its output may still be pulling
  // from it. The move constructor leaves no copies either.
  ~Audio();

  // Plays a clip; with every slot in use the oldest voice gives up its slot. Fails when the clip is
  // not playable, the pitch is outside [MinPitch, MaxPitch], the pan is not finite or this tick's
  // orders are full.
  core::Result<VoiceId> play(const PlayRequest& request);
  // Plays every request or, when any of them would fail, none.
  core::Result<std::vector<VoiceId>> playAll(std::span<const PlayRequest> requests);
  // Fades a voice out and releases it. A voice that already ended is ignored.
  void stop(VoiceId voice);
  // Changes a playing voice's gain (0 to 1, values outside are clamped) without starting it again:
  // the mixer ramps to it. A voice that already ended is ignored.
  void setGain(VoiceId voice, float gain);
  // Moves a playing voice between the sides (-1 left to 1 right) in the same way.
  void setPan(VoiceId voice, float pan);
  // Replaces the music with a song from its start, a hard cut as in the original (sound.c:
  // playMusic). Fails when the font or the song is missing or this tick's orders are full.
  core::Result<void> playMusic(const MusicRequest& request);
  // Cuts the music (sound.c: stopBGM).
  void stopMusic();
  // Sets a volume, from 0 to 1 (values outside are clamped); the mixer ramps to it.
  void setVolume(VolumeControl control, float volume);
  [[nodiscard]] float volume(VolumeControl control) const;

  // Turns the sound chip's reverb on or off (on from the start, as the original sets it at boot:
  // sound.c: initializeMusic). Off, the voices still carry their send but nothing is heard of it.
  void setReverb(bool enabled);
  [[nodiscard]] bool reverb() const { return game_.controls.reverb(); }

  // Whether a voice has not reported its end yet.
  [[nodiscard]] bool isActive(VoiceId voice) const;
  [[nodiscard]] std::size_t activeVoiceCount() const;
  // The clip frame a voice had reached when the audio thread last mixed it (it keeps the last one
  // after the voice ends), or nothing before it started or once another voice took its slot. A
  // clock for what must follow the sound, like a movie's frames.
  [[nodiscard]] std::optional<std::uint64_t> position(VoiceId voice) const;

  // Once per game frame: takes the voices that ended, sends this frame's orders and lets the output
  // advance by seconds.
  void update(double seconds);

private:
  // What the game thread keeps: its voices, the songs it holds and the volumes it set.
  struct GameSide {
    VoiceBook voices;
    MusicHold music;
    MixControls controls;
  };

  GameSide game_;
  // Declared last, so the output stops before the clips and songs held above are let go.
  std::unique_ptr<AudioShared> shared_;
};

} // namespace dwe::audio
