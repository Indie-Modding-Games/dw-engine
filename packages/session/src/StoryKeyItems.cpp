#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <CoreYaml.hpp>
#include <InventoryAdapter.hpp>
#include <ItemKeeper.hpp>
#include <PlayerToolsAdapter.hpp>
#include <SectionRules.hpp>
#include <StoryAdapter.hpp>
#include <StoryKeyItems.hpp>
#include <YamlReader.hpp>

#include <utility>

namespace dwe::session {

namespace {

using assets::YamlReader;
using core::YamlNode;

constexpr std::string_view SectionText = "the story's items";
constexpr std::string_view BagText = "a bag of the story";
constexpr std::string_view KeyItemText = "a key item of the story";
constexpr std::string_view BagsKey = "bags";
constexpr std::string_view ItemsKey = "items";
constexpr std::string_view BagVariableKey = "variable";
constexpr std::string_view FromKey = "from";
constexpr std::string_view SlotsKey = "slots";
constexpr std::string_view BagTriggerKey = "trigger";
constexpr std::string_view KeyItemKey = "item";
constexpr std::string_view AfterKey = "after";
constexpr std::string_view UntilKey = "until";
constexpr std::string_view GaveBag = "story items: the bag has {} slots";
constexpr std::string_view GaveItem = "story items: '{}' given";
constexpr std::string_view TookItem = "story items: '{}' taken back";

std::int32_t numberAt(YamlReader& reader, const YamlNode& node, std::string_view key) {
  return reader.integer<std::int32_t>(reader.field(node, key));
}

StoryBagSize readBag(YamlReader& reader, const YamlNode& node) {
  if (!reader.expectKeys(node, BagText, {BagVariableKey, FromKey, SlotsKey, BagTriggerKey})) {
    return {};
  }
  return {.variable = numberAt(reader, node, BagVariableKey),
          .from = numberAt(reader, node, FromKey),
          .slots = numberAt(reader, node, SlotsKey),
          .trigger = numberAt(reader, node, BagTriggerKey)};
}

StoryKeyItem readKeyItem(YamlReader& reader, const YamlNode& node) {
  if (!reader.expectKeys(node, KeyItemText, {KeyItemKey, AfterKey}, {UntilKey})) {
    return {};
  }
  StoryKeyItem key{.item = reader.text(reader.field(node, KeyItemKey)),
                   .after = numberAt(reader, node, AfterKey),
                   .until = std::nullopt};
  if (node.find(UntilKey) != nullptr) {
    key.until = numberAt(reader, node, UntilKey);
  }
  return key;
}

} // namespace

core::Result<StoryItemRules> readStoryItemRules(const ruleset::Section& section) {
  YamlReader reader;
  StoryItemRules rules;
  if (!reader.expectKeys(section.node, SectionText, {BagsKey, ItemsKey})) {
    return std::unexpected{reader.error(section.file)};
  }
  for (const YamlNode& node : reader.sequence(reader.field(section.node, BagsKey), BagsKey)) {
    rules.bags.push_back(readBag(reader, node));
  }
  for (const YamlNode& node : reader.sequence(reader.field(section.node, ItemsKey), ItemsKey)) {
    rules.items.push_back(readKeyItem(reader, node));
  }
  return reader.finish(std::move(rules), section.file);
}

ruleset::SectionChecks StoryKeyItems::sectionChecks() const {
  return {{std::string{StoryItemsSection}, checkWith(readStoryItemRules)}};
}

core::Result<void> StoryKeyItems::readRules(const ruleset::Ruleset& rules) {
  rules_ = {};
  if (const ruleset::Section* section = rules.section(StoryItemsSection)) {
    auto read = readStoryItemRules(*section);
    if (!read) {
      return std::unexpected{read.error()};
    }
    rules_ = std::move(*read);
  }
  return {};
}

void StoryKeyItems::tick(GameSession& /*session*/, const ruleset::ClockAdvance& /*advance*/) {
  if (desc_.story == nullptr || desc_.inventory == nullptr || desc_.story->scriptRunning()) {
    return;
  }
  for (const StoryBagSize& bag : rules_.bags) {
    keepBag(bag);
  }
  for (const StoryKeyItem& key : rules_.items) {
    keepItem(key);
  }
}

// A guest keeps the bag it got at a host's place, whatever its own story says.
void StoryKeyItems::keepBag(const StoryBagSize& bag) {
  game::story::StoryState& state = desc_.story->state();
  if (!state.trigger(bag.trigger).value_or(false) &&
      state.variable(bag.variable).value_or(0) < bag.from) {
    return;
  }
  (void)state.setTrigger(bag.trigger, true);
  game::inventory::Inventory& inventory = desc_.inventory->inventory();
  if (inventory.state().slotCount < bag.slots && inventory.setSlotCount(bag.slots)) {
    core::logInfo("{}", core::formatMessage(GaveBag, bag.slots));
  }
}

void StoryKeyItems::keepItem(const StoryKeyItem& key) {
  const auto item = desc_.inventory->items().handleOf(key.item);
  const game::story::StoryState& state = desc_.story->state();
  if (!item || !state.trigger(key.after).value_or(false)) {
    return;
  }
  game::inventory::Inventory& bag = desc_.inventory->inventory();
  const bool inTools = desc_.tools != nullptr && desc_.tools->holdsItem(key.item);
  if (key.until && state.trigger(*key.until).value_or(false)) {
    if (const std::int32_t held = bag.totalOf(*item); held > 0) {
      bag.remove(*item, held);
      core::logInfo("{}", core::formatMessage(TookItem, key.item));
    }
    return;
  }
  const bool kept = desc_.keeper != nullptr && desc_.keeper->store().keptCount(*item) > 0;
  if (inTools || kept || bag.totalOf(*item) > 0) {
    return;
  }
  if ((desc_.tools != nullptr && desc_.tools->giveItem(key.item)) || bag.add(*item, 1).taken()) {
    core::logInfo("{}", core::formatMessage(GaveItem, key.item));
  }
}

} // namespace dwe::session
