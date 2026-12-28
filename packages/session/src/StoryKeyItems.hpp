#pragma once

#include <CoreError.hpp>
#include <Ruleset.hpp>
#include <SessionSystem.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::session {

class InventoryAdapter;
class ItemKeeper;
class PlayerToolsAdapter;
class StoryAdapter;

inline constexpr std::string_view StoryItemsSection = "story_items";

// A bigger bag of the story: the player has it once `variable` reaches `from`, and `trigger` shows
// it on the player page.
struct StoryBagSize {
  std::int32_t variable = 0;
  std::int32_t from = 0;
  std::int32_t slots = 0;
  std::int32_t trigger = 0;

  friend bool operator==(const StoryBagSize&, const StoryBagSize&) = default;
};

// A key item of the story: the player has it once trigger `after` is set and, for one the story
// takes back, only until trigger `until` is set.
struct StoryKeyItem {
  std::string item;
  std::int32_t after = 0;
  std::optional<std::int32_t> until;

  friend bool operator==(const StoryKeyItem&, const StoryKeyItem&) = default;
};

struct StoryItemRules {
  std::vector<StoryBagSize> bags;
  std::vector<StoryKeyItem> items;
};

core::Result<StoryItemRules> readStoryItemRules(const ruleset::Section& section);

struct StoryKeyItemsDesc {
  // They must outlive the system; without the story or the inventory it does nothing.
  StoryAdapter* story = nullptr;
  InventoryAdapter* inventory = nullptr;
  PlayerToolsAdapter* tools = nullptr;
  const ItemKeeper* keeper = nullptr;
};

// Gives every co-op player the story's bags and key items (docs/architecture/multiplayer.md,
// «Shared world interactions»): the story is shared but the bag is each player's, and a script
// gives its item only to the player who runs it. Works from the story's own facts while no script
// runs, so it also mends a save that already missed one.
class StoryKeyItems final : public SessionSystem {
public:
  explicit StoryKeyItems(StoryKeyItemsDesc desc) : desc_{desc} {}

  [[nodiscard]] ruleset::SectionChecks sectionChecks() const override;
  core::Result<void> readRules(const ruleset::Ruleset& rules) override;
  void tick(GameSession& session, const ruleset::ClockAdvance& advance) override;

private:
  void keepBag(const StoryBagSize& bag);
  void keepItem(const StoryKeyItem& key);

  StoryKeyItemsDesc desc_;
  StoryItemRules rules_;
};

} // namespace dwe::session
