#pragma once

#include <AmbienceDirector.hpp>
#include <AmbienceMoment.hpp>
#include <Audio.hpp>
#include <AudioVoice.hpp>
#include <VirtualFileSystem.hpp>

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <vector>

#include "ambience/ClipLoader.hpp"

namespace dwe::app {

// Turns the loops and the calls an ambience director answers into voices of the Nature bus.
class NatureVoices {
public:
  // `audio` may be null (no sound); both must outlive the voices.
  NatureVoices(audio::Audio* audio, const assets::VirtualFileSystem& files)
      : audio_{audio}, clips_{files} {}
  ~NatureVoices();
  NatureVoices(const NatureVoices&) = delete;
  NatureVoices& operator=(const NatureVoices&) = delete;
  NatureVoices(NatureVoices&&) = delete;
  NatureVoices& operator=(NatureVoices&&) = delete;

  // Whether anything would be heard: there is audio and its volume is not zero.
  [[nodiscard]] bool heard() const;
  // Moves the director one frame and its voices with it.
  void update(double seconds, const game::ambience::AmbienceMoment& moment,
              game::ambience::AmbienceDirector& director);
  // Stops every voice and lets go of every clip.
  void stop();

  [[nodiscard]] std::size_t callCount() const { return calls_.size(); }
  [[nodiscard]] std::size_t voiceCount() const { return loops_.size() + calls_.size(); }
  [[nodiscard]] std::size_t clipCount() const { return clips_.clipCount(); }

private:
  struct Loop {
    audio::VoiceId voice;
    float gain = 0.0F;
    float pan = 0.0F;
  };
  // A call that plays, or that waits for its clip.
  struct Call {
    game::ambience::AmbienceCall call;
    std::optional<audio::VoiceId> voice;
    double waited = 0.0;
  };

  void playLoops(const game::ambience::AmbienceDirector& director);
  void playCalls(double seconds, const game::ambience::AmbienceDirector& director);

  audio::Audio* audio_;
  ClipLoader clips_;
  std::map<std::uint32_t, Loop> loops_;
  std::vector<Call> calls_;
};

} // namespace dwe::app
