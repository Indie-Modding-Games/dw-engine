#pragma once

#include <CoreError.hpp>

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::game::modes {

inline constexpr std::string_view ClassicMode = "classic";
inline constexpr std::string_view FolderMode = "folder";
inline constexpr std::string_view LegacyStoryMode = "original";
inline constexpr std::string_view DefaultMode = FolderMode;

// The battle systems a mode may play (battle::battleSystemOf's names); an older save plays the
// original's.
inline constexpr std::string_view ClassicBattle = "classic";
inline constexpr std::string_view FolderBattle = "folder";
inline constexpr std::string_view DefaultBattle = ClassicBattle;

// Where a mode starts: the field, after the title screen and a new game's questions, as every mode
// in the new game's list; any other entry is a screen (a UI document of that name) that a launcher
// starts with --mode, never listed.
inline constexpr std::string_view FieldEntry = "field";

[[nodiscard]] std::string_view currentModeId(std::string_view saved);

// A mode id, or an entry's name: a-z, 0-9 and '_', from a letter.
[[nodiscard]] bool isModeId(std::string_view id);

struct OptionPin {
  std::string option;
  std::string value;

  friend bool operator==(const OptionPin&, const OptionPin&) = default;
};

struct GameMode {
  // The mode's folder name, which mode.yaml repeats: a-z, 0-9 and '_', from a letter.
  std::string id;
  // Localization keys of its name and its line in the mode list.
  std::string nameKey;
  std::string descriptionKey;
  // The ruleset a new game of the mode starts with.
  std::string ruleset;
  // The rulesets the new game's rules screen may choose from for this mode; `ruleset` is one. With
  // only one, the screen is not shown.
  std::vector<std::string> rulesets;
  // A new game's battle system and the ones its player may switch to (`battle` among them).
  std::string battle{DefaultBattle};
  std::vector<std::string> battles{std::string{DefaultBattle}};
  // Where the mode goes in the list: lower first, then by id.
  std::int32_t order = 0;
  std::vector<OptionPin> options;
  // The options a new game of the mode starts with; its player may change them, for that game only.
  std::vector<OptionPin> start{};
  // Whether a new game of the mode may be a randomized run (docs/modules/game/randomizer.md).
  bool randomizer = false;
  std::string entry{FieldEntry};

  [[nodiscard]] bool startsInField() const { return entry == FieldEntry; }

  friend bool operator==(const GameMode&, const GameMode&) = default;
};

core::Result<GameMode> parseGameMode(std::string_view yaml, std::string_view folder);

[[nodiscard]] bool takesProgressFrom(const GameMode& save, const GameMode& world);

} // namespace dwe::game::modes
