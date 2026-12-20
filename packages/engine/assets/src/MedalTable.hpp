#pragma once

#include <CoreError.hpp>
#include <CoreYaml.hpp>
#include <TableComposition.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::assets {

class VirtualFileSystem;

// A step of a medal's ladder: reached when the medal's first award condition counts `at`; `tint`
// colours its picture (#rrggbb, may be empty).
struct MedalTier {
  std::string id;
  std::int64_t at = 0;
  std::string tint;
};

// A medal has at most this many tiers.
inline constexpr std::size_t MaxMedalTiers = 4;

// A medal of `data/medals` (packages/content/schemas/medals.schema.json): the executable's
// MEDAL_NAMES and MEDAL_DESCRIPTIONS, which the medals chart shows (game_menu.c: renderMedalView).
struct MedalEntry {
  std::string id;
  std::int32_t index = 0;
  std::string name;
  // The three lines under the name; a missing line is empty.
  std::array<std::string, 3> description;
  // A pack's medal: its picture's image id and the conditions it is given on
  // (packages/game/collections: parseAwardConditions), kept as data here.
  std::string picture;
  std::optional<core::YamlNode> award;
  // Whether a pack added it (the engine gave its index).
  bool added = false;
  // A secret medal: "???" and only its hint (a text key, may be empty) until it is held.
  bool hidden = false;
  std::string hint;
  // The game option the medal belongs to (an options-menu setting, such as poop_cleanup): while
  // it is off the medal is left out of the collections and never given. Empty for every medal.
  std::string option;
  // Its tiers, lowest first; none for most medals.
  std::vector<MedalTier> tiers;
};

struct MedalTable {
  std::vector<MedalEntry> medals;

  // The medal with this number, or nullptr.
  [[nodiscard]] const MedalEntry* find(std::int32_t index) const;
};

// How the packs' files of the table compose: medals by id (TableComposition.hpp).
inline constexpr std::array<EntrySection, 1> MedalEntrySections{
    {{.section = "medals", .entryKey = "id"}}};
inline constexpr TableComposition MedalComposition{.sections = MedalEntrySections};

// Parses the text of `data/medals`; `added` are the ids the engine numbered. Unknown and missing
// keys are errors.
core::Result<MedalTable> parseMedalTable(std::string_view yaml,
                                         const std::set<std::string, std::less<>>& added = {});

// Reads `data/medals` composed from every pack that has it; nothing when none has it.
core::Result<std::optional<MedalTable>> loadMedalTable(const VirtualFileSystem& vfs);

} // namespace dwe::assets
