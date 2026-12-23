#pragma once

#include <CoreError.hpp>
#include <SessionSystem.hpp>
#include <StoryMedals.hpp>
#include <TableMedals.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::session {

class BattleAdapter;
class CardsAdapter;
class CollectionRecord;
class InventoryAdapter;
class PoopCareAdapter;
class StoryAdapter;
class TournamentAdapter;

// The ruleset section of the medals.
inline constexpr std::string_view MedalsSection = "medals";

// The sound the award notice plays when its box opens (tamer.c: tamerTickAwardSomething,
// playSound(0, 7)).
struct AwardSound {
  std::int64_t slot = 0;
  std::int64_t sound = 0;
};

struct MedalsRules {
  game::story::MedalRules medals;
  AwardSound awardSound;
};

// Reads the medals section; errors name the file and line.
core::Result<MedalsRules> readMedalsRules(const ruleset::Section& section);

// The game's options the medals read: the difficulty played on, for the medals that ask for one,
// and the options switched off, whose medals (assets::MedalEntry::option) are never given.
struct MedalOptions {
  std::string difficulty{};
  std::set<std::string, std::less<>> off{};
};

struct MedalsAdapterDesc {
  // They must outlive the adapter.
  StoryAdapter* story = nullptr;
  const BattleAdapter* battle = nullptr;
  const InventoryAdapter* inventory = nullptr;
  const CardsAdapter* cards = nullptr;
  // data/medals and what its pack medals read and are kept in; without them only the ruleset's
  // medals are checked.
  const assets::VirtualFileSystem* files = nullptr;
  CollectionRecord* record = nullptr;
  const TournamentAdapter* tournament = nullptr;
  // The poop cleanup, for the medals of the carer level; attached once it exists.
  const PoopCareAdapter* carer = nullptr;
  // The shops of card packs, for the medal of the duel cards; attached once they exist.
  const CardMarket* cardMarket = nullptr;
  MedalOptions options{};
};

// The medals the field gives (tamer.c: checkMedalConditions) and the notice they leave due
// (MEDAL_AWARD_PENDING), which the game shows with the tamer level's (tamerTickAwardSomething).
// The medals are the story's triggers; the notice is not saved, as in the original.
class MedalsAdapter final : public SessionSystem {
public:
  explicit MedalsAdapter(MedalsAdapterDesc desc);

  [[nodiscard]] ruleset::SectionChecks sectionChecks() const override;
  // Reads the medals section; without one no medal is checked.
  core::Result<void> readRules(const ruleset::Ruleset& rules) override;
  core::Result<void> startNewGame(GameSession& session) override;
  void afterLoad(GameSession& session) override;

  // One frame of the player walking freely: gives the medals whose conditions hold, adds the tamer
  // levels they bring, and leaves the notice due.
  void check(GameSession& session);

  // Whether a medal notice is due.
  [[nodiscard]] bool awardPending() const { return awardPending_; }
  void clearAward() { awardPending_ = false; }
  [[nodiscard]] const std::optional<MedalsRules>& rules() const { return rules_; }

  // data/medals, every medal of it: the base ones and those the packs add.
  [[nodiscard]] const std::optional<assets::MedalTable>& table() const { return table_.table(); }
  [[nodiscard]] bool holds(const assets::MedalEntry& medal) const;
  [[nodiscard]] std::int32_t heldCount() const;
  // How far each award condition and tier of the table's medal at `medal` is; empty for a medal
  // without an award list (the base medals keep the ruleset's conditions).
  [[nodiscard]] MedalGoals goalsOf(const GameSession& session, std::size_t medal) const;
  // The next tier notice due, oldest first.
  [[nodiscard]] std::optional<TierNotice> takeTierNotice() { return table_.takeTierNotice(); }
  void setOptions(MedalOptions options) { desc_.options = std::move(options); }
  // The systems made after this one.
  void attach(const PoopCareAdapter* carer, const CardMarket* market) {
    desc_.carer = carer;
    desc_.cardMarket = market;
  }

private:
  MedalsAdapterDesc desc_;
  TableMedals table_;
  std::optional<MedalsRules> rules_;
  bool awardPending_ = false;
};

} // namespace dwe::session
