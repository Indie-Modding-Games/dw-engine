#pragma once

#include <CoreError.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

// The island notebook's goals (data/notebook, docs/modding/notebook.md). Packs add goals by id.
namespace dwe::session {

inline constexpr std::string_view NotebookId = "data/notebook";

// One way to know that an entry is finished; an entry is, when any of its ways holds.
struct NotebookSign {
  std::optional<std::int32_t> trigger;
  // A bit of a pack's wide register.
  std::optional<std::int32_t> wide;
  std::int32_t bit = 0;
  std::optional<std::int32_t> variable;
  std::int32_t atLeast = 1;
  // The first visit to a map.
  std::optional<std::string> visited;
};

struct NotebookEntry {
  std::string id;
  // The map of the entry, and its place on the notebook's map, each in 0..1.
  std::string place;
  float x = 0.0F;
  float y = 0.0F;
  // The drawings' common name: the screens add _pen, _ink, _col and the others.
  std::string drawing;
  std::vector<NotebookSign> done;
  // The story can take it back: then it goes back to its last hint.
  bool lost = false;
  // It is there only with these packs.
  std::vector<std::string> packs;
  // It is about a place that stays closed while a game keeps the original's content.
  bool additions = false;
};

struct NotebookPoints {
  std::int32_t points = 1;
  std::vector<std::int32_t> triggers;
};

// A count towards the goal: a story variable, the points of the triggers set, or one while the
// partner is of none of the species.
struct NotebookTally {
  std::string id;
  std::int32_t goal = 1;
  std::optional<std::int32_t> variable;
  std::vector<NotebookPoints> points;
  std::vector<std::string> partnerNot;
};

struct NotebookGoal {
  std::string id;
  // Its texts are the keys <texts>.title, <texts>.<entry>.name and so on.
  std::string texts;
  std::vector<std::string> packs;
  // It gives way to another pack's own version of it.
  std::vector<std::string> withoutPacks;
  bool renewedMaps = false;
  bool additions = false;
  std::string picture;
  // Its small drawing on the tab that opens it.
  std::string icon;
  std::vector<NotebookTally> tallies;
  // Finished when any of these holds; without them, when all its entries are.
  std::vector<NotebookSign> done;
  std::vector<NotebookEntry> entries;
};

struct NotebookTable {
  // The story trigger that says the notebook was handed over.
  std::int32_t ownedTrigger = 0;
  // The goals' texts are the keys <texts>.<goal without its pack>.title and so on.
  std::string texts;
  std::string map;
  std::vector<NotebookGoal> goals;
};

core::Result<NotebookTable> parseNotebook(std::string_view yaml);
// The mounted packs' notebook, without the goals and entries whose packs are missing.
core::Result<std::optional<NotebookTable>> loadNotebook(const assets::VirtualFileSystem& files);

} // namespace dwe::session
