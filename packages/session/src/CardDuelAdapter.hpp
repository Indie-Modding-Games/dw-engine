#pragma once

#include <CardDuelCards.hpp>
#include <CardDuelMatch.hpp>
#include <CardDuelRules.hpp>
#include <SaveSections.hpp>
#include <SectionRules.hpp>

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string_view>
#include <utility>

namespace dwe::assets {
class VirtualFileSystem;
}

namespace dwe::session {

class StoryAdapter;
class InventoryAdapter;

// What routine 265's operand asks the card dispenser for.
enum class CardDuelMode : std::uint8_t {
  Practice = 0,
  TrainingEasy = 1,
  TrainingNormal = 2,
  TrainingHard = 3,
  ShowDeck = 4,
};

// Routine 265's answer in the rules' result variable.
enum class CardDuelAnswer : std::uint8_t { NoPack = 0, Won = 1, Lost = 2, Left = 3, DeckShown = 4 };

// The duels a save has played.
struct CardDuelStats {
  std::uint32_t duels = 0;
  std::uint32_t wins = 0;
  bool practiceDone = false;
  std::array<std::uint32_t, game::card_duel::TrainingLevels> trainingWins{};
  bool operator==(const CardDuelStats&) const = default;
};

using CardDuelDeck = std::array<game::card_duel::CardId, game::card_duel::DeckSize>;

// The save's cards, deck and duel record: the card_duel save section. Each save has its own.
class CardDuelRecord final : public game::save::SectionSerializer {
public:
  static constexpr std::uint8_t MaxCopies = 99;

  [[nodiscard]] core::Result<core::YamlNode> write() const override;
  core::Result<void> read(const core::YamlNode& state) override;
  // A save from before the card duels: no cards and no duel played.
  core::Result<void> readMissing() override;

  void clear();
  // Adds one copy of a card, up to MaxCopies; false when the save already holds that many.
  bool addCard(game::card_duel::CardId card);
  // Takes up to `count` copies of a card; the last one leaves the collection.
  void removeCards(game::card_duel::CardId card, std::uint8_t count);
  [[nodiscard]] const std::map<game::card_duel::CardId, std::uint8_t>& collection() const {
    return collection_;
  }
  [[nodiscard]] const std::optional<CardDuelDeck>& deck() const { return deck_; }
  void setDeck(const CardDuelDeck& deck) { deck_ = deck; }
  template <class Self>
  [[nodiscard]] auto& stats(this Self& self) {
    return std::forward_like<Self&>(self.stats_);
  }

private:
  std::map<game::card_duel::CardId, std::uint8_t> collection_;
  std::optional<CardDuelDeck> deck_;
  CardDuelStats stats_;
};

struct CardDuelAdapterDesc {
  // The packs (the card pack's duel/ folder), the story (the result variable) and the bag (the
  // bits a training win pays); they must outlive the adapter.
  const assets::VirtualFileSystem* files = nullptr;
  StoryAdapter* story = nullptr;
  InventoryAdapter* inventory = nullptr;
};

// What a finished duel gave.
struct CardDuelReward {
  CardDuelAnswer answer = CardDuelAnswer::Left;
  std::int32_t bits = 0;
};

// The card duels inside the game (routine 265, the card dispenser): the card pack's data when the
// player's card-game disc was extracted, the save's cards and deck, the duel the dispenser starts
// and what its end gives. Without the pack every duel stays locked.
class CardDuelAdapter final : public SectionSystem<game::card_duel::CardDuelRules> {
public:
  static constexpr std::string_view SaveName = "card_duel";

  explicit CardDuelAdapter(CardDuelAdapterDesc desc);

  core::Result<void> addSaveSections(game::save::SaveSections& sections) override;
  core::Result<void> startNewGame(GameSession& session) override;

  // The card pack's data, read once; nullptr without the pack or the rules.
  [[nodiscard]] const game::card_duel::CardDuelData* data();
  [[nodiscard]] const game::card_duel::CardDuelRules* rules() const {
    return sectionRules() ? &*sectionRules() : nullptr;
  }
  [[nodiscard]] const CardDuelRecord& record() const { return record_; }
  [[nodiscard]] CardDuelRecord& record() { return record_; }

  // The save's deck: the one it holds, else the starter deck, lent and added to the collection.
  core::Result<CardDuelDeck> playerDeck();
  // The duel a mode starts: the save's deck against the mode's opponent, from `seed`.
  core::Result<game::card_duel::MatchSetup> setupFor(CardDuelMode mode, std::uint64_t seed);
  // Records a finished duel (or one the player left) and pays what it gives.
  core::Result<CardDuelReward> finish(CardDuelMode mode, game::card_duel::MatchResult result);
  // Writes routine 265's answer for the story.
  core::Result<void> answer(CardDuelAnswer value);

private:
  CardDuelAdapterDesc desc_;
  CardDuelRecord record_;
  std::optional<game::card_duel::CardDuelData> data_;
  bool dataRead_ = false;
};

} // namespace dwe::session
