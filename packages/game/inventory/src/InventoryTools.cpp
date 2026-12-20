#include <CoreMessage.hpp>
#include <CoreYaml.hpp>
#include <InventoryTools.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <format>
#include <utility>

#include "messages.hpp"

namespace dwe::game::inventory {

namespace {

using assets::YamlReader;
using core::YamlNode;

constexpr std::string_view ToolsKey = "tools";
constexpr std::string_view IdKey = "id";
constexpr std::string_view TriggerKey = "trigger";
constexpr std::string_view ToolItemKey = "item";
constexpr std::string_view SpriteKey = "sprite";
constexpr std::string_view IconKey = "icon";
constexpr std::string_view OptionKey = "option";
constexpr std::string_view GaugeKey = "gauge";
constexpr std::string_view ShownKey = "shown";

constexpr std::int32_t FirstOriginalTrigger = 45;
constexpr std::int32_t OriginalBoxes = 4;

std::optional<std::string> optionalText(YamlReader& reader, const YamlNode& node,
                                        std::string_view key) {
  const YamlNode* value = node.find(key);
  return value != nullptr ? std::optional{reader.text(*value)} : std::nullopt;
}

ToolRule readTool(YamlReader& reader, const YamlNode& node) {
  if (!reader.expectKeys(
          node, messages::ToolText, {IdKey},
          {TriggerKey, ToolItemKey, SpriteKey, IconKey, OptionKey, GaugeKey, ShownKey})) {
    return {};
  }
  ToolRule tool;
  tool.id = reader.text(reader.field(node, IdKey));
  if (const YamlNode* trigger = node.find(TriggerKey)) {
    tool.trigger = reader.integer<std::int32_t>(*trigger);
  }
  tool.item = optionalText(reader, node, ToolItemKey);
  tool.sprite = optionalText(reader, node, SpriteKey);
  tool.icon = optionalText(reader, node, IconKey);
  tool.option = optionalText(reader, node, OptionKey);
  tool.gauge = optionalText(reader, node, GaugeKey);
  if (const YamlNode* shown = node.find(ShownKey)) {
    const std::string text = reader.text(*shown);
    if (text == "owned") {
      tool.shown = ToolShown::Owned;
    } else if (text != "always") {
      reader.fail(*shown, core::formatMessage(messages::UnknownToolShown, text));
    }
  }
  if (reader.ok() && !tool.trigger && !tool.item) {
    reader.fail(node, core::formatMessage(messages::ToolWithoutOwner, tool.id));
  }
  return tool;
}

} // namespace

core::Result<ToolRules> parseToolRules(const ruleset::Section& section) {
  YamlReader reader;
  const YamlNode& root = section.node;
  if (!reader.expectKeys(root, messages::ToolsText, {ToolsKey})) {
    return std::unexpected{reader.error(section.file)};
  }
  ToolRules rules;
  for (const YamlNode& entry : reader.sequence(reader.field(root, ToolsKey), ToolsKey)) {
    rules.tools.push_back(readTool(reader, entry));
    if (!reader.ok()) {
      break;
    }
    const auto same = std::ranges::count(rules.tools, rules.tools.back().id, &ToolRule::id);
    if (same > 1) {
      reader.fail(entry, core::formatMessage(messages::ToolTwice, rules.tools.back().id));
    }
  }
  if (!reader.ok()) {
    return std::unexpected{reader.error(section.file)};
  }
  return rules;
}

ToolRules originalToolRules() {
  ToolRules rules;
  for (std::int32_t box = 0; box < OriginalBoxes; ++box) {
    ToolRule tool;
    tool.id = std::format("player_item_{}", box);
    tool.trigger = FirstOriginalTrigger + box;
    tool.sprite = std::format("player-item-{}", box);
    rules.tools.push_back(std::move(tool));
  }
  return rules;
}

const ToolRule* toolForItem(const ToolRules& rules, std::string_view item) {
  const auto found = std::ranges::find_if(
      rules.tools, [&](const ToolRule& tool) { return tool.item && *tool.item == item; });
  return found == rules.tools.end() ? nullptr : &*found;
}

bool ownsTool(const ToolRule& rule, const ToolBox& box, const TriggerSet& trigger) {
  if (rule.trigger) {
    return trigger && trigger(*rule.trigger);
  }
  return box.held.contains(rule.id);
}

std::vector<ToolSlot> toolSlots(const ToolRules& rules, const ToolBox& box,
                                const TriggerSet& trigger, const OptionOn& option) {
  std::vector<ToolSlot> slots;
  for (const ToolRule& rule : rules.tools) {
    if (rule.option && !(option && option(*rule.option))) {
      continue;
    }
    const bool owned = ownsTool(rule, box, trigger);
    if (rule.shown == ToolShown::Owned && !owned) {
      continue;
    }
    slots.push_back({.rule = &rule, .owned = owned});
  }
  return slots;
}

} // namespace dwe::game::inventory
