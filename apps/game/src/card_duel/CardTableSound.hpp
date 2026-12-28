#pragma once

#include <Audio.hpp>
#include <VirtualFileSystem.hpp>

#include "card_duel/CardDuelScreen.hpp"
#include "card_duel/CardSoundPlayer.hpp"
#include "card_duel/CardTableMusic.hpp"

namespace dwe::app {

// What a card table sounds like: its music, and the cards that move on it.
struct CardTableSound {
  // Both must outlive it.
  CardTableSound(audio::Audio& audio, const assets::VirtualFileSystem& files)
      : music{audio, files}, cards{audio, files} {}

  // Once per frame, in real seconds.
  void update(double seconds, const CardDuelScreen& screen) {
    music.update(seconds, cardTableMoment(screen), screen.shown().look.music);
    cards.update(seconds);
  }

  CardTableMusic music;
  CardSoundPlayer cards;
};

} // namespace dwe::app
