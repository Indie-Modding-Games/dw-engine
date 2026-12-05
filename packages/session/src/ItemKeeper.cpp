#include <CoreAssert.hpp>
#include <CoreLog.hpp>
#include <InventoryAdapter.hpp>
#include <ItemKeeper.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <cstddef>
#include <format>
#include <string>
#include <utility>

namespace dwe::session {

namespace {

using assets::YamlReader;
using core::YamlNode;

constexpr std::string_view LinesSectionKey = "lines_section";
constexpr std::string_view LinesKey = "lines";
constexpr std::string_view AskKey = "ask";
constexpr std::string_view ChoicesKey = "choices";
constexpr std::string_view FarewellKey = "farewell";
constexpr std::string_view MaxCountKey = "max_count";
constexpr std::string_view StepKey = "step";
// The save section of what the keeper holds.
constexpr std::string_view KeeperSaveName = "item_keeper";
constexpr std::string_view KeptKey = "kept";
constexpr std::string_view ItemKey = "item";
constexpr std::string_view CountKey = "count";

std::int32_t nonNegative(YamlReader& reader, const YamlNode& parent, std::string_view key) {
  const YamlNode& node = reader.field(parent, key);
  const auto value = reader.integer<std::int32_t>(node);
  if (reader.ok() && value < 0) {
    reader.fail(node, std::format("{} cannot be negative", key));
  }
  return value;
}

core::Result<void> checkItemKeeperSection(const ruleset::Section& section) {
  if (auto read = readItemKeeperRules(section); !read) {
    return std::unexpected{read.error()};
  }
  return {};
}

} // namespace

core::Result<ItemKeeperRules> readItemKeeperRules(const ruleset::Section& section) {
  YamlReader reader;
  const YamlNode& root = section.node;
  if (!reader.expectKeys(root, ItemKeeperSection,
                         {LinesSectionKey, LinesKey, MaxCountKey, StepKey})) {
    return std::unexpected{reader.error(section.file)};
  }
  ItemKeeperRules rules{.linesSection = nonNegative(reader, root, LinesSectionKey),
                        .lines = {},
                        .maxCount = nonNegative(reader, root, MaxCountKey),
                        .step = nonNegative(reader, root, StepKey)};
  const YamlNode& lines = reader.field(root, LinesKey);
  if (reader.expectKeys(lines, LinesKey, {AskKey, ChoicesKey, FarewellKey})) {
    rules.lines = {.ask = nonNegative(reader, lines, AskKey),
                   .choices = nonNegative(reader, lines, ChoicesKey),
                   .farewell = nonNegative(reader, lines, FarewellKey)};
  }
  return reader.finish(std::move(rules), section.file);
}

namespace {

// From the keeper to the bag: the bag's stack of the item stops at its most. 0 when it cannot.
std::int32_t takeCount(const ItemKeeperRules& rules, KeeperAmount amount, const KeeperRow& row,
                       std::int32_t kept, const game::inventory::Inventory& bag) {
  const std::int32_t maxStack = bag.rules().bag.maxStack;
  const std::int32_t inBag = bag.countOf(row.item);
  switch (amount) {
  case KeeperAmount::One:
    return inBag >= maxStack ? 0 : 1;
  case KeeperAmount::Ten:
    return kept < rules.step || inBag > maxStack - rules.step ? 0 : rules.step;
  case KeeperAmount::Stack:
    return std::min(kept, maxStack - inBag);
  }
  return 0;
}

// From the bag to the keeper: the keeper holds at most maxCount of an item. 0 when it cannot.
std::int32_t leaveCount(const ItemKeeperRules& rules, KeeperAmount amount, const KeeperRow& row,
                        std::int32_t kept, const game::inventory::Inventory& bag) {
  switch (amount) {
  case KeeperAmount::One:
    return bag.countOf(row.item) == 0 ? 0 : 1;
  case KeeperAmount::Ten:
    return row.count < rules.step || kept > rules.maxCount - rules.step ? 0 : rules.step;
  case KeeperAmount::Stack:
    return std::min(row.count, rules.maxCount - kept);
  }
  return 0;
}

std::string_view amountName(KeeperAmount amount) {
  switch (amount) {
  case KeeperAmount::One:
    return "one";
  case KeeperAmount::Ten:
    return "ten";
  case KeeperAmount::Stack:
    return "the stack";
  }
  return "the stack";
}

} // namespace

core::Result<YamlNode> KeeperStore::write() const {
  YamlNode kept = YamlNode::sequence();
  for (const auto& [item, count] : kept_) {
    YamlNode entry = YamlNode::mapping();
    entry.set(std::string{ItemKey}, YamlNode::scalar(item));
    entry.set(std::string{CountKey}, YamlNode::scalar(std::to_string(count)));
    kept.append(std::move(entry));
  }
  YamlNode root = YamlNode::mapping();
  root.set(std::string{KeptKey}, std::move(kept));
  return root;
}

core::Result<void> KeeperStore::read(const YamlNode& state) {
  YamlReader reader;
  std::map<std::string, std::int32_t, std::less<>> kept;
  if (reader.expectKeys(state, KeeperSaveName, {KeptKey})) {
    for (const YamlNode& entry : reader.sequence(reader.field(state, KeptKey), KeptKey)) {
      if (!reader.expectKeys(entry, KeptKey, {ItemKey, CountKey})) {
        continue;
      }
      const std::string item = reader.text(reader.field(entry, ItemKey));
      if (const std::int32_t count = nonNegative(reader, entry, CountKey); count > 0) {
        kept[item] = count;
      }
    }
  }
  auto read = reader.finish(std::move(kept), std::string{KeeperSaveName});
  if (!read) {
    return std::unexpected{read.error()};
  }
  kept_ = std::move(*read);
  return {};
}

core::Result<void> KeeperStore::readMissing() {
  kept_.clear();
  return {};
}

const assets::ItemTable& KeeperStore::items() const {
  DWE_ASSERT(desc_->inventory != nullptr);
  return desc_->inventory->items();
}

std::int32_t KeeperStore::keptCount(assets::ItemHandle item) const {
  const auto found = kept_.find(items().at(item).id);
  return found == kept_.end() ? 0 : found->second;
}

void KeeperStore::setKept(assets::ItemHandle item, std::int32_t count) {
  const std::string& id = items().at(item).id;
  if (count <= 0) {
    kept_.erase(id);
  } else {
    kept_[id] = count;
  }
}

std::vector<KeeperRow> KeeperStore::keptRows() const {
  const game::inventory::Inventory& bag = desc_->inventory->inventory();
  const std::int32_t maxStack = bag.rules().bag.maxStack;
  const auto slots = bag.slots();
  const bool freeSlot = std::ranges::any_of(slots, [](const auto& slot) { return !slot; });
  std::vector<KeeperRow> rows;
  for (const assets::ItemEntry& entry : items().entries()) {
    const auto found = kept_.find(entry.id);
    if (found == kept_.end() || found->second <= 0) {
      continue;
    }
    const assets::ItemHandle item = items().handleOf(entry);
    const bool roomInStack = std::ranges::any_of(slots, [&](const auto& slot) {
      return slot && slot->item == item && slot->count != maxStack;
    });
    rows.push_back({.item = item, .count = found->second, .movable = freeSlot || roomInStack});
  }
  // itemKeeperFillItemList walks the items by number.
  std::ranges::stable_sort(rows, {},
                           [this](const KeeperRow& row) { return items().at(row.item).index; });
  return rows;
}

std::vector<std::optional<KeeperRow>> KeeperStore::bagRows() const {
  std::vector<std::optional<KeeperRow>> rows;
  for (const auto& slot : desc_->inventory->inventory().slots()) {
    if (!slot) {
      rows.emplace_back();
      continue;
    }
    rows.push_back(KeeperRow{.item = slot->item,
                             .count = slot->count,
                             .movable = keptCount(slot->item) != (*rules_)->maxCount});
  }
  return rows;
}

bool KeeperStore::move(KeeperSide from, const KeeperRow& row, KeeperAmount amount) {
  if (!*rules_ || !row.movable) {
    return false;
  }
  game::inventory::Inventory& bag = desc_->inventory->inventory();
  const std::int32_t kept = keptCount(row.item);
  const bool fromKeeper = from == KeeperSide::Kept;
  const std::int32_t count = fromKeeper ? takeCount(**rules_, amount, row, kept, bag)
                                        : leaveCount(**rules_, amount, row, kept, bag);
  if (count <= 0 || (fromKeeper && count > kept)) {
    return false;
  }
  if (fromKeeper) {
    setKept(row.item, kept - count);
    bag.add(row.item, count);
  } else {
    bag.remove(row.item, count);
    setKept(row.item, kept + count);
  }
  core::logDebug("[port:keeper] keeperMove (shop/script_menu.c:2061): {} of {} from the {}, kept "
                 "now {}",
                 amountName(amount), items().at(row.item).id, fromKeeper ? "keeper" : "bag",
                 keptCount(row.item));
  return true;
}

bool KeeperStore::keep(assets::ItemHandle item, std::int32_t count) {
  if (!*rules_ || count <= 0) {
    return false;
  }
  const std::int32_t kept = keptCount(item);
  if (kept > (*rules_)->maxCount - count) {
    return false;
  }
  setKept(item, kept + count);
  return true;
}

ItemKeeper::ItemKeeper(ItemKeeperDesc desc) : desc_(desc) {}

ruleset::SectionChecks ItemKeeper::sectionChecks() const {
  return {{std::string{ItemKeeperSection}, checkItemKeeperSection}};
}

core::Result<void> ItemKeeper::readRules(const ruleset::Ruleset& rules) {
  const ruleset::Section* section = rules.section(ItemKeeperSection);
  if (section == nullptr) {
    rules_.reset();
    return {};
  }
  auto read = readItemKeeperRules(*section);
  if (!read) {
    return std::unexpected{read.error()};
  }
  rules_ = std::move(*read);
  return {};
}

core::Result<void> ItemKeeper::addSaveSections(game::save::SaveSections& sections) {
  return sections.add(std::string{KeeperSaveName}, store_, game::save::MigrationChain{});
}

core::Result<void> ItemKeeper::startNewGame(GameSession& /*session*/) {
  store_.clear();
  visit_.reset();
  return {};
}

void ItemKeeper::open(ItemKeeperVisit visit) {
  if (!rules_ || desc_.inventory == nullptr) {
    core::logDebug("[port:keeper] tickItemKeeper (shop/script_menu.c:892): the ruleset has no "
                   "item_keeper section; the visit closes at once");
    return;
  }
  lines_.load("keeper");
  visit_ = std::move(visit);
}

void ItemKeeper::close() {
  visit_.reset();
}

const ItemKeeperRules& ItemKeeper::rules() const {
  DWE_ASSERT(rules_.has_value());
  return *rules_;
}

const assets::ItemTable& ItemKeeper::items() const {
  DWE_ASSERT(desc_.inventory != nullptr);
  return desc_.inventory->items();
}

std::string ItemKeeper::lineKey(std::int32_t line) const {
  return rules_ ? lines_.keyOf(rules_->linesSection, line) : std::string{};
}

} // namespace dwe::session
