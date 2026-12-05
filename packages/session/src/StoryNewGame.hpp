#pragma once

#include <CoreError.hpp>
#include <DigimonTable.hpp>
#include <NewGameStory.hpp>
#include <OriginalIndex.hpp>
#include <Ruleset.hpp>
#include <StoryPlayerRecord.hpp>
#include <StoryState.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

namespace dwe::session {

// How a new game's story starts: data/new_game_story, field/warps' start and the ruleset's digimon
// table, whose species numbers the raised triggers and the story's species orders use.
class StoryNewGame {
public:
  // Reads data/new_game_story, field/warps' start and the ruleset's digimon table; only the first
  // must be there.
  core::Result<void> read(const assets::VirtualFileSystem& files, const ruleset::Ruleset& rules);
  // The story as a new game with this first partner leaves it: the triggers data/new_game_story
  // sets, the ones its opening sets when field/warps starts after it, and the partner's raised
  // trigger. A trigger the document does not know at the start (its paths disagree, or game code
  // may set it) starts clear, and the log says so.
  [[nodiscard]] game::story::StoryState state(std::string_view firstPartner,
                                              game::story::StoryCapacity capacity,
                                              const StoryPlayerRecord& record) const;
  // The ruleset's digimon table, when the rules named one the packs have.
  [[nodiscard]] const assets::DigimonTable* digimonTable() const {
    return digimon_ ? &*digimon_ : nullptr;
  }
  // The same as it is kept, for the NPCs, which must see it change.
  [[nodiscard]] const std::optional<assets::DigimonTable>* digimonSlot() const { return &digimon_; }
  // The number of a species in that table.
  [[nodiscard]] std::optional<std::int32_t> numberOf(std::string_view species) const;
  // The disc's numbers of the table's species, for the orders of a module that names them so.
  [[nodiscard]] const species::OriginalIndex& originals() const { return originals_; }
  // Whether a new game's state is the one data/new_game_story leaves (the default), or clear but
  // for the partner's raised trigger, for the original's opening to set it.
  void seed(bool seed) { seeded_ = seed; }

private:
  std::optional<assets::NewGameStory> story_;
  std::string fieldStartMap_;
  std::int32_t fieldStartExit_ = 0;
  std::optional<assets::DigimonTable> digimon_;
  species::OriginalIndex originals_;
  bool seeded_ = true;
};

} // namespace dwe::session
