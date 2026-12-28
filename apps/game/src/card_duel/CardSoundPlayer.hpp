#pragma once

#include <Audio.hpp>
#include <AudioClip.hpp>
#include <AudioVoice.hpp>
#include <CardSounds.hpp>
#include <CommandId.hpp>
#include <RouteTable.hpp>
#include <VirtualFileSystem.hpp>

#include <cstddef>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "ambience/ClipLoader.hpp"

namespace dwe::app {

// The sounds of the cards that move on a screen (command card_sound): the same one asked again at
// once is one, at most three are heard together, and the music is never touched for them. They are
// read with the first command and kept, a few hundred kilobytes.
class CardSoundPlayer {
public:
  static constexpr std::string_view Name = "card_sounds";
  static constexpr auto routes() {
    using routing::as;
    using routing::ValueOf;
    return routing::commands(routing::on<contract::CommandId::CardSound>(&CardSoundPlayer::ask,
                                                                         as<ValueOf<std::string>>));
  }

  // Both must outlive it.
  CardSoundPlayer(audio::Audio& audio, const assets::VirtualFileSystem& files)
      : audio_{&audio}, files_{&files}, loader_{files} {}

  // Plays the sound of that name; one that is not there, or not read yet, is silent. An empty name
  // only gets the sounds ready.
  void ask(const std::string& name);
  // Once per frame, in real seconds.
  void update(double seconds);

  [[nodiscard]] bool ready() const { return open_ && waiting_.empty(); }

private:
  struct Sound {
    float volume = 0.0F;
    std::vector<std::string> files;
    std::vector<std::shared_ptr<const audio::Clip>> clips;
    std::size_t next = 0;
    double askedAt = -1.0;
  };

  void open();

  audio::Audio* audio_;
  const assets::VirtualFileSystem* files_;
  ClipLoader loader_;
  std::map<std::string, Sound, std::less<>> sounds_;
  // The names whose files are still being read.
  std::vector<std::string> waiting_;
  // What plays, the oldest first.
  std::vector<audio::VoiceId> voices_;
  double now_ = 0.0;
  bool open_ = false;
};

} // namespace dwe::app
