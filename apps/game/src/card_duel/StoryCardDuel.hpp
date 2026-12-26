#pragma once

#include <CardDecks.hpp>
#include <CardDuelAdapter.hpp>
#include <StoryScenes.hpp>

#include <cstdint>

namespace dwe::assets {
class VirtualFileSystem;
}

namespace dwe::app {

class CardDeckScreen;
class CardDuelScreen;

struct StoryCardDuelDesc {
  // They must outlive it; without the adapter or the card pack the dispenser's duels answer that
  // there is no pack and close at once.
  CardDuelScreen* screen = nullptr;
  session::CardDuelAdapter* adapter = nullptr;
  const assets::VirtualFileSystem* files = nullptr;
  // The deck builder over the save's decks; without them the deck is only shown.
  CardDeckScreen* builder = nullptr;
  session::DeckDesk* decks = nullptr;
};

// The card dispenser's duels (routine 265's CardDuel screen): the mode in the operand starts a
// duel of the save's deck on the run's card duel screen, or opens its deck builder; once the screen
// closes the save counts the duel, pays what it gives, the answer goes to the story and the
// story's waiting routine goes on.
class StoryCardDuel {
public:
  explicit StoryCardDuel(StoryCardDuelDesc desc) : desc_{desc} {}

  // Opens the CardDuel screen; false for any other screen.
  bool take(const session::StoryScreenRequest& request);
  // Once per frame: tells the story once the screen closed.
  void update(session::StoryScenes& scenes);
  [[nodiscard]] bool active() const;
  // Escape leaves the duel as cancel does.
  void act(std::string_view action);

private:
  [[nodiscard]] bool open(session::CardDuelMode mode);
  [[nodiscard]] bool openDecks(const game::card_duel::CardDuelData& data);
  void finish();

  StoryCardDuelDesc desc_;
  session::CardDuelMode mode_ = session::CardDuelMode::Practice;
  std::uint64_t duels_ = 0;
  bool open_ = false;
  bool waiting_ = false;
};

} // namespace dwe::app
