#pragma once

#include <AssetsMusic.hpp>
#include <Audio.hpp>
#include <CoreError.hpp>
#include <SoundFont.hpp>
#include <VirtualFileSystem.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace dwe::session {

// sound.c's music on the game's audio: a font of music/<font>/ is loaded when its song first plays
// and kept until another one plays; a font that does not load warns once. While a movie holds it,
// nothing plays.
class MusicPlayer {
public:
  // The audio and the file system must outlive the player.
  MusicPlayer(audio::Audio& audio, const assets::VirtualFileSystem& files)
      : audio_(&audio), files_(&files) {}

  // sound.c: stopBGM.
  void stop();
  // sound.c: playMusic, seqOpen and seqPlay. The font stays loaded across songs.
  void play(std::int64_t font, std::int64_t track);
  // Whether a font's song is the one playing (seqOpen plays the first song for one past the last),
  // and whether any song plays.
  [[nodiscard]] bool playing(std::int64_t font, std::int64_t track) const;
  [[nodiscard]] bool playingAny() const { return currentTrack_.has_value(); }

  // A movie holds the music (main.c: finalizeMusic) until release; release says whether it held.
  void hold() { held_ = true; }
  bool release();
  [[nodiscard]] bool held() const { return held_; }

private:
  struct LoadedFont {
    std::int64_t font = 0;
    std::shared_ptr<audio::SoundFont> synth;
    assets::MusicFont meta;
  };

  const LoadedFont* load(std::int64_t font);

  audio::Audio* audio_;
  const assets::VirtualFileSystem* files_;
  // sound.c: CURRENT_SEQ_TRACK, the song playing; none after a stop.
  std::optional<std::int64_t> currentTrack_;
  std::optional<LoadedFont> loaded_;
  std::set<std::int64_t> failedFonts_;
  bool held_ = false;
};

// An asset of the packs by its id.
core::Result<std::vector<std::byte>> readMusicAsset(const assets::VirtualFileSystem& files,
                                                    const std::string& id);

} // namespace dwe::session
