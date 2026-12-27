#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <GameSession.hpp>
#include <InventoryAdapter.hpp>
#include <PlayerToolsAdapter.hpp>
#include <SectionRules.hpp>
#include <StoryAdapter.hpp>
#include <YamlReader.hpp>

#include <utility>

namespace dwe::session {

namespace {

using core::YamlNode;

constexpr std::string_view HeldKey = "held";
constexpr std::string_view SaveText = "the player_tools save section";
constexpr std::string_view MovedToTools = "player tools: '{}' left the bag for the tool box";

} // namespace

core::Result<YamlNode> PlayerToolsSave::write() const {
  YamlNode held = YamlNode::sequence();
  for (const std::string& id : box_.held) {
    held.append(YamlNode::scalar(id));
  }
  YamlNode root = YamlNode::mapping();
  root.set(std::string{HeldKey}, std::move(held));
  return root;
}

core::Result<void> PlayerToolsSave::read(const YamlNode& state) {
  assets::YamlReader reader;
  if (!reader.expectKeys(state, SaveText, {HeldKey})) {
    return std::unexpected{reader.error(PlayerToolsSaveName)};
  }
  game::inventory::ToolBox box;
  for (const YamlNode& entry : reader.sequence(reader.field(state, HeldKey), HeldKey)) {
    box.held.insert(reader.text(entry));
  }
  auto read = reader.finish(std::move(box), PlayerToolsSaveName);
  if (!read) {
    return std::unexpected{read.error()};
  }
  box_ = std::move(*read);
  return {};
}

core::Result<void> PlayerToolsSave::readMissing() {
  box_ = {};
  return {};
}

ruleset::SectionChecks PlayerToolsAdapter::sectionChecks() const {
  return {
      {std::string{game::inventory::ToolsSectionName}, checkWith(game::inventory::parseToolRules)}};
}

core::Result<void> PlayerToolsAdapter::readRules(const ruleset::Ruleset& rules) {
  rules_ = game::inventory::originalToolRules();
  if (const ruleset::Section* section = rules.section(game::inventory::ToolsSectionName)) {
    auto read = game::inventory::parseToolRules(*section);
    if (!read) {
      return std::unexpected{read.error()};
    }
    rules_ = std::move(*read);
  }
  return {};
}

core::Result<void> PlayerToolsAdapter::addSaveSections(game::save::SaveSections& sections) {
  return sections.add(std::string{PlayerToolsSaveName}, save_, game::save::MigrationChain{});
}

core::Result<void> PlayerToolsAdapter::startNewGame(GameSession& /*session*/) {
  save_.box() = {};
  return {};
}

void PlayerToolsAdapter::tick(GameSession& /*session*/, const ruleset::ClockAdvance& /*advance*/) {
  (void)takeFromBag();
}

void PlayerToolsAdapter::afterLoad(GameSession& /*session*/) {
  (void)takeFromBag();
}

void PlayerToolsAdapter::setOption(std::string_view option, bool on) {
  if (on) {
    options_.emplace(option);
  } else if (const auto found = options_.find(option); found != options_.end()) {
    options_.erase(found);
  }
}

bool PlayerToolsAdapter::optionOn(std::string_view option) const {
  return options_.contains(option);
}

bool PlayerToolsAdapter::holdsItem(std::string_view item) const {
  const game::inventory::ToolRule* tool = game::inventory::toolForItem(rules_, item);
  return tool != nullptr && save_.box().held.contains(tool->id);
}

bool PlayerToolsAdapter::giveItem(std::string_view item) {
  const game::inventory::ToolRule* tool = game::inventory::toolForItem(rules_, item);
  if (tool == nullptr) {
    return false;
  }
  save_.box().held.insert(tool->id);
  return true;
}

void PlayerToolsAdapter::removeItem(std::string_view item) {
  if (const auto* tool = game::inventory::toolForItem(rules_, item)) {
    save_.box().held.erase(tool->id);
  }
}

bool PlayerToolsAdapter::takeFromBag() {
  if (desc_.inventory == nullptr) {
    return false;
  }
  bool moved = false;
  for (const game::inventory::ToolRule& tool : rules_.tools) {
    if (!tool.item) {
      continue;
    }
    const auto handle = desc_.inventory->items().handleOf(*tool.item);
    if (!handle) {
      continue;
    }
    const std::int32_t held = desc_.inventory->inventory().totalOf(*handle);
    if (held <= 0) {
      continue;
    }
    desc_.inventory->inventory().remove(*handle, held);
    save_.box().held.insert(tool.id);
    core::logInfo("{}", core::formatMessage(MovedToTools, *tool.item));
    moved = true;
  }
  return moved;
}

std::vector<game::inventory::ToolSlot> PlayerToolsAdapter::slots() const {
  const StoryAdapter* story = desc_.story;
  return game::inventory::toolSlots(
      rules_, save_.box(),
      [story](std::int32_t trigger) {
        return story != nullptr && story->state().trigger(trigger).value_or(false);
      },
      [this](std::string_view option) { return optionOn(option); });
}

} // namespace dwe::session
