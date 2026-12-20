#pragma once

#include <CoreError.hpp>
#include <Ruleset.hpp>

#include <cstdint>
#include <functional>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

// The player page's tool slots (rules/<id>/player_tools.yaml; apps/docs/modules/game/inventory.md):
// the fishing rods the original shows and the tools the engine adds, such as the poop kit, listed
// as data in their slot order. A tool is owned through a story trigger (the rods) or held in the
// player's tool box, which takes in the bag item the tool stands for.
namespace dwe::game::inventory {

inline constexpr std::string_view ToolsSectionName = "player_tools";
// When a tool takes a slot: always (the rods' boxes, empty until owned) or only while owned.
enum class ToolShown : std::uint8_t { Always, Owned };

struct ToolRule {
  std::string id;
  // Owned while this story trigger is set; without it, while the tool box holds the tool.
  std::optional<std::int32_t> trigger;
  // The bag item the tool box takes in (an id of data/items).
  std::optional<std::string> item;
  // The skin sprite drawn in the slot (the skin's player-items sheet), where the skin has it.
  std::optional<std::string> sprite;
  // The item whose icon the slot shows otherwise (an id of data/items); `item` by default.
  std::optional<std::string> icon;
  // The game option (a user setting) the tool needs on to take a slot.
  std::optional<std::string> option;
  // A gauge the slot shows under it (poop_bag: the poop kit's bag fill).
  std::optional<std::string> gauge;
  ToolShown shown = ToolShown::Always;

  friend bool operator==(const ToolRule&, const ToolRule&) = default;
};

struct ToolRules {
  std::vector<ToolRule> tools;
};

core::Result<ToolRules> parseToolRules(const ruleset::Section& section);

// The original's four boxes (game_menu.c: renderPlayerInfoView, triggers 45 to 48), for a ruleset
// without the section.
[[nodiscard]] ToolRules originalToolRules();

// The tool a bag item stands for, or nullptr.
[[nodiscard]] const ToolRule* toolForItem(const ToolRules& rules, std::string_view item);

// The tools the player holds outside the story's triggers, by id.
struct ToolBox {
  std::set<std::string> held;

  friend bool operator==(const ToolBox&, const ToolBox&) = default;
};

struct ToolSlot {
  const ToolRule* rule = nullptr;
  bool owned = false;
};

using TriggerSet = std::function<bool(std::int32_t)>;
using OptionOn = std::function<bool(std::string_view)>;

[[nodiscard]] bool ownsTool(const ToolRule& rule, const ToolBox& box, const TriggerSet& trigger);

// The tools that take a slot, in the rules' order: those whose option is on, and among them the
// owned-only ones while owned.
[[nodiscard]] std::vector<ToolSlot> toolSlots(const ToolRules& rules, const ToolBox& box,
                                              const TriggerSet& trigger, const OptionOn& option);

} // namespace dwe::game::inventory
