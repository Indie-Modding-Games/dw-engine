#pragma once

#include <CoreError.hpp>
#include <CoreYaml.hpp>
#include <InventoryTools.hpp>
#include <Ruleset.hpp>
#include <SaveSections.hpp>
#include <SessionSystem.hpp>

#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::session {

class InventoryAdapter;
class StoryAdapter;

inline constexpr std::string_view PlayerToolsSaveName = "player_tools";

struct PlayerToolsDesc {
  // They must outlive the adapter; without the inventory no bag item moves to the tool box, without
  // the story no trigger tool is owned.
  InventoryAdapter* inventory = nullptr;
  const StoryAdapter* story = nullptr;
};

// The tool box's `player_tools` save section: the tools held, by id. A save without it holds none.
class PlayerToolsSave final : public game::save::SectionSerializer {
public:
  [[nodiscard]] core::Result<core::YamlNode> write() const override;
  core::Result<void> read(const core::YamlNode& state) override;
  core::Result<void> readMissing() override;

  template <class Self>
  [[nodiscard]] auto& box(this Self& self) {
    return std::forward_like<Self&>(self.box_);
  }

private:
  game::inventory::ToolBox box_;
};

// The player page's tools (game::inventory::ToolRules, the `player_tools` section): the tool box
// and the slots the page shows. A bag item that a tool stands for leaves the bag for the tool box,
// after a load (a save from before the tool) and on each tick (a purchase, a gift).
class PlayerToolsAdapter final : public SessionSystem {
public:
  explicit PlayerToolsAdapter(PlayerToolsDesc desc) : desc_(desc) {}

  [[nodiscard]] ruleset::SectionChecks sectionChecks() const override;
  core::Result<void> readRules(const ruleset::Ruleset& rules) override;
  core::Result<void> addSaveSections(game::save::SaveSections& sections) override;
  core::Result<void> startNewGame(GameSession& session) override;
  void tick(GameSession& session, const ruleset::ClockAdvance& advance) override;
  void afterLoad(GameSession& session) override;

  [[nodiscard]] const game::inventory::ToolRules& rules() const { return rules_; }
  [[nodiscard]] const game::inventory::ToolBox& box() const { return save_.box(); }

  // A user setting a tool may need on (ToolRule::option).
  void setOption(std::string_view option, bool on);
  [[nodiscard]] bool optionOn(std::string_view option) const;

  // Whether the tool box holds the tool a bag item stands for, and gives it; false when no tool
  // stands for the item (the item then belongs in the bag).
  [[nodiscard]] bool holdsItem(std::string_view item) const;
  bool giveItem(std::string_view item);
  // The story took the item (remove_item).
  void removeItem(std::string_view item);
  // Moves every bag item a tool stands for into the tool box; true when one moved.
  bool takeFromBag();

  // The slots the player page shows, in order.
  [[nodiscard]] std::vector<game::inventory::ToolSlot> slots() const;

private:
  PlayerToolsDesc desc_;
  game::inventory::ToolRules rules_ = game::inventory::originalToolRules();
  PlayerToolsSave save_;
  std::set<std::string, std::less<>> options_;
};

} // namespace dwe::session
