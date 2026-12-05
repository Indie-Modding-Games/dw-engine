#pragma once

#include <StorySectionRules.hpp>
#include <StoryState.hpp>

#include <cstdint>
#include <functional>
#include <optional>
#include <set>

namespace dwe::session {

// The first partner's raised trigger is 0x200 + its number, for numbers below 0x3f (main.c: main
// raises it before the new game's section; script_common.c: setDigimonRaised).
inline constexpr std::int32_t FirstRaisedTrigger = 0x200;
inline constexpr std::int32_t RaisedSpeciesLimit = 0x3f;
// The medals are triggers 0x16c + number (script_common.c: hasMedal); the player page counts 18
// (game_menu.c: renderPlayerInfoView).
inline constexpr std::int32_t FirstMedalTrigger = 0x16c;
inline constexpr std::int32_t MedalCount = 18;
// The medals chart shows the first 15 (game_menu.c: renderMedalView).
inline constexpr std::int32_t ChartedMedalCount = 15;
// The player page's four item boxes show triggers 45 to 48: the old rod, the amazing rod and two
// more (game_menu.c: renderPlayerInfoView; fish.c: getBestFishingRod).
inline constexpr std::int32_t FirstPlayerItemTrigger = 45;
inline constexpr std::int32_t PlayerItemCount = 4;

// The species another save section kept as raised (the evolution section), by number.
using RaisedSource = std::function<std::set<std::int32_t>()>;

// What the story keeps of the player's own record: the raised species, the medals and the player
// page's items, all of them triggers of the story's state.
class StoryPlayerRecord {
public:
  // The state must outlive the record.
  explicit StoryPlayerRecord(game::story::StoryState& state) : state_{&state} {}

  // The raised species, by number: the story owns them as triggers 0x200 + number, as the
  // original does (script_common.c: setDigimonRaised), and the ruleset's extra range
  // (ExtraRaisedRange) past those. A number past both (the hidden content's partners) is kept apart
  // and saved by the evolution section; a negative one is never raised.
  [[nodiscard]] bool raised(std::int32_t species) const;
  void markRaised(std::int32_t species);
  [[nodiscard]] std::set<std::int32_t> raisedSpecies() const;
  // The trigger that marks a species raised, if it has one.
  [[nodiscard]] std::optional<std::int32_t> raisedTrigger(std::int32_t species) const;
  // Whether the player holds this medal (script_common.c: hasMedal).
  [[nodiscard]] bool hasMedal(std::int32_t medal) const;
  // How many medals the player has, as the player page counts them.
  [[nodiscard]] std::int32_t medalCount() const;
  // Whether the player page's item box `slot` (0 to PlayerItemCount - 1) shows its item.
  [[nodiscard]] bool hasPlayerItem(std::int32_t slot) const;
  // Whether a trigger is one of the record's: a raised species, a medal or a player page's item.
  [[nodiscard]] bool ownsTrigger(std::int32_t trigger) const;

  // The extra raised range of the rules last read.
  void setExtraRange(ExtraRaisedRange range) { extraRange_ = range; }
  // Where a save from before the story section takes its raised species from (createGameSystems:
  // the evolution section's); without it such a save starts with none raised.
  void setSavedRaised(RaisedSource source) { savedRaised_ = std::move(source); }
  // A new game: only its first partner, when numbered past the raised triggers (a randomized
  // starter), is raised apart from the state.
  void startNewGame(std::optional<std::int32_t> starter);
  // A loaded save: the species past the triggers' numbers (the hidden content's) are kept only as
  // the evolution section's raised list, read before the story's section.
  void keepSavedUnnumbered();
  // A save from before the story section: the species the evolution section kept as raised raise
  // their triggers, which is what the original keeps them as.
  void raiseSaved();

private:
  game::story::StoryState* state_;
  ExtraRaisedRange extraRange_;
  // The raised species with no trigger of their own (numbers from RaisedSpeciesLimit past the
  // extra range: the hidden content's partners); the evolution section saves them with the rest.
  std::set<std::int32_t> unnumbered_;
  RaisedSource savedRaised_;
};

} // namespace dwe::session
