#include <CoreAssert.hpp>
#include <CoreLog.hpp>
#include <GameSession.hpp>
#include <InventoryAdapter.hpp>
#include <Partner.hpp>
#include <SessionMessages.hpp>
#include <SessionYamlFields.hpp>
#include <ShopCounter.hpp>
#include <ShopTable.hpp>
#include <StoryAdapter.hpp>
#include <YamlReader.hpp>

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <string>
#include <utility>

#include "shop_messages.hpp"

namespace dwe::session {

namespace {

using assets::YamlReader;
using core::YamlNode;
using messages::formatMessage;

constexpr std::string_view KeeperLinesSectionKey = "keeper_lines_section";
constexpr std::string_view OwnerlessLinesSectionKey = "ownerless_lines_section";
constexpr std::string_view RecycleTriggerKey = "recycle_trigger";
constexpr std::string_view AmountStepKey = "amount_step";
constexpr std::string_view NothingToSellKey = "nothing_to_sell";
constexpr std::string_view ChoicesKey = "choices";
constexpr std::string_view FarewellAfterTradeKey = "farewell_after_trade";
constexpr std::string_view BitsKey = "bits";
constexpr std::string_view BuyPromptKey = "buy_prompt";
constexpr std::string_view SellPromptKey = "sell_prompt";
constexpr std::string_view ThanksKey = "thanks";
constexpr std::string_view AnythingElseKey = "anything_else";
constexpr std::string_view DiscountKey = "discount";
constexpr std::string_view RecycleChoicesKey = "recycle_choices";
constexpr std::string_view SoldOutKey = "sold_out";
constexpr std::string_view RecyclableKey = "recyclable";
constexpr std::string_view RecycleMaxKey = "recycle_max";
constexpr std::string_view StallsKey = "stalls";
// The save section of the recycle shop's stock.
constexpr std::string_view ShopSaveName = "shop";
constexpr std::string_view RecycledKey = "recycled";
constexpr std::string_view CountKey = "count";
constexpr std::string_view ItemKey = "item";

ShopLines readLines(YamlReader& reader, const YamlNode& node) {
  if (!reader.expectKeys(node, messages::ShopLinesText,
                         {GreetingKey, NothingToSellKey, ChoicesKey, FarewellAfterTradeKey,
                          FarewellKey, BitsKey, BuyPromptKey, SellPromptKey, ThanksKey,
                          AnythingElseKey, DiscountKey, RecycleChoicesKey, SoldOutKey})) {
    return {};
  }
  return {.greeting = nonNegativeField(reader, node, GreetingKey),
          .nothingToSell = nonNegativeField(reader, node, NothingToSellKey),
          .choices = nonNegativeField(reader, node, ChoicesKey),
          .farewellAfterTrade = nonNegativeField(reader, node, FarewellAfterTradeKey),
          .farewell = nonNegativeField(reader, node, FarewellKey),
          .bits = nonNegativeField(reader, node, BitsKey),
          .buyPrompt = nonNegativeField(reader, node, BuyPromptKey),
          .sellPrompt = nonNegativeField(reader, node, SellPromptKey),
          .thanks = nonNegativeField(reader, node, ThanksKey),
          .anythingElse = nonNegativeField(reader, node, AnythingElseKey),
          .discount = nonNegativeField(reader, node, DiscountKey),
          .recycleChoices = nonNegativeField(reader, node, RecycleChoicesKey),
          .soldOut = nonNegativeField(reader, node, SoldOutKey)};
}

} // namespace

core::Result<ShopCounterRules> readShopCounterRules(const ruleset::Section& section) {
  YamlReader reader;
  const YamlNode& root = section.node;
  if (!reader.expectKeys(root, messages::ShopSectionText,
                         {KeeperLinesSectionKey, OwnerlessLinesSectionKey, RecycleTriggerKey,
                          RecyclableKey, RecycleMaxKey, AmountStepKey, LinesKey},
                         {StallsKey})) {
    return std::unexpected{reader.error(section.file)};
  }
  ShopCounterRules rules{
      .keeperLinesSection = nonNegativeField(reader, root, KeeperLinesSectionKey),
      .ownerlessLinesSection = nonNegativeField(reader, root, OwnerlessLinesSectionKey),
      .recycleTrigger = nonNegativeField(reader, root, RecycleTriggerKey),
      .recyclable = {},
      .recycleMax = nonNegativeField(reader, root, RecycleMaxKey),
      .amountStep = nonNegativeField(reader, root, AmountStepKey),
      .lines = readLines(reader, reader.field(root, LinesKey)),
      .stalls = readShopStalls(reader, root)};
  assets::readEntryList(reader, reader.field(root, RecyclableKey), RecyclableKey, rules.recyclable);
  return reader.finish(std::move(rules), section.file);
}

bool StoryStock::isSet(std::int32_t trigger) const {
  if (story_ == nullptr) {
    return false;
  }
  const auto set = story_->state().trigger(trigger);
  return set.value_or(false);
}

bool StoryStock::stocksExtra(const assets::ItemEntry& item) const {
  return extra_ && extra_(item);
}

core::Result<YamlNode> RecycleStock::write() const {
  return itemCountsNode(RecycledKey, recycled_);
}

core::Result<void> RecycleStock::read(const YamlNode& state) {
  YamlReader reader;
  std::map<std::string, std::int32_t, std::less<>> recycled;
  if (reader.expectKeys(state, ShopSaveName, {RecycledKey})) {
    for (const YamlNode& entry : reader.sequence(reader.field(state, RecycledKey), RecycledKey)) {
      if (reader.expectKeys(entry, RecycledKey, {ItemKey, CountKey})) {
        const std::string item = reader.text(reader.field(entry, ItemKey));
        recycled[item] = nonNegativeField(reader, entry, CountKey);
      }
    }
  }
  auto read = reader.finish(std::move(recycled), std::string{ShopSaveName});
  if (!read) {
    return std::unexpected{read.error()};
  }
  recycled_ = std::move(*read);
  return {};
}

core::Result<void> RecycleStock::readMissing() {
  recycled_.clear();
  return {};
}

bool RecycleStock::isSet(std::int32_t trigger) const {
  const auto& items = counter_->trade_.items();
  const std::int32_t base = counter_->desc_.inventory->inventory().rules().shop.stockTriggerBase;
  const assets::ItemEntry* item = items.findByOriginalIndex(trigger - base);
  return item != nullptr && count(items.handleOf(*item)) > 0;
}

std::int32_t RecycleStock::count(assets::ItemHandle item) const {
  const auto found = recycled_.find(counter_->trade_.items().at(item).id);
  return found == recycled_.end() ? 0 : found->second;
}

void RecycleStock::recycleLost(const std::vector<game::inventory::Stack>& lost) {
  const std::optional<ShopCounterRules>& rules = counter_->sectionRules();
  if (!rules) {
    return;
  }
  for (const game::inventory::Stack& stack : lost) {
    const assets::ItemEntry& item = counter_->trade_.items().at(stack.item);
    if (!rules->recyclable.contains(item)) {
      continue;
    }
    std::int32_t& count = recycled_[item.id];
    count = std::min(count + stack.count, rules->recycleMax);
    core::logDebug("[port:shop] handleItemLoss (script_common.c:1372): {} x{} to the recycle "
                   "shop, now {}",
                   item.id, stack.count, count);
  }
}

void RecycleStock::sold(assets::ItemHandle item, std::int32_t amount) {
  recycled_[counter_->trade_.items().at(item).id] -= amount;
}

ShopCounter::ShopCounter(ShopCounterDesc desc)
    : SectionSystem{{.section = ShopSection, .read = readShopCounterRules}},
      desc_(std::move(desc)) {}

core::Result<void> ShopCounter::addSaveSections(game::save::SaveSections& sections) {
  return sections.add(std::string{ShopSaveName}, recycleStock_, game::save::MigrationChain{});
}

core::Result<void> ShopCounter::startNewGame(GameSession& /*session*/) {
  recycleStock_.clear();
  return {};
}

void ShopCounter::open(ShopVisit visit) {
  if (!sectionRules() || desc_.inventory == nullptr) {
    core::logDebug("[port:shop] openShop (script_common.c:1618): the ruleset has no shop section; "
                   "the visit closes at once");
    return;
  }
  if (visit.stall) {
    if (*visit.stall >= sectionRules()->stalls.size()) {
      core::logWarning(
          "{}", formatMessage(messages::UnknownStall, *visit.stall, sectionRules()->stalls.size()));
      return;
    }
    stallStock_.open(sectionRules()->stalls[*visit.stall]);
  }
  visit.recycle = !visit.stall && (visit.recycle || recycles());
  if (auto loaded = talk_.load(); !loaded) {
    core::logWarning("[port:shop] getShopkeeperLine (script_common.c:1174): {}",
                     loaded.error().message);
  }
  visit_ = std::move(visit);
  core::logDebug(
      "[port:shop] {}: keeper '{}'{}, lines section {}",
      visit_->recycle ? "openRecycleShop (script_menu.c:584)" : "openShop (script_common.c:1618)",
      visit_->keeperSpecies, visit_->ownerless ? " (ownerless)" : "", talk_.linesSection(*visit_));
}

void ShopCounter::close() {
  if (visit_) {
    core::logDebug("[port:shop] openShop (script_common.c:1618): visit closed");
  }
  visit_.reset();
}

const ShopCounterRules& ShopCounter::rules() const {
  DWE_ASSERT(sectionRules().has_value());
  return *sectionRules();
}

bool ShopCounter::recycles() const {
  return sectionRules() && storyStock_.isSet(sectionRules()->recycleTrigger);
}

const game::inventory::StockTriggers& ShopTrade::triggers() const {
  if (counter_->recycling()) {
    return counter_->recycleStock_;
  }
  if (counter_->atStall()) {
    return counter_->stallStock_;
  }
  return counter_->storyStock_;
}

game::inventory::Inventory& ShopTrade::bag() const {
  return counter_->desc_.inventory->inventory();
}

std::vector<game::inventory::ShopOffer> ShopTrade::stock() const {
  return game::inventory::shopStock(bag(), items(), triggers());
}

std::vector<game::inventory::SaleOffer> ShopTrade::saleOffers() const {
  return game::inventory::saleOffers(bag(), items());
}

std::int32_t ShopTrade::owned(assets::ItemHandle item) const {
  return bag().totalOf(item);
}

std::int32_t ShopTrade::shownBuyPrice(assets::ItemHandle item) const {
  return game::inventory::buyPrice(bag(), items().at(item), game::inventory::Buyer{});
}

std::int32_t ShopTrade::sellPrice(assets::ItemHandle item) const {
  return game::inventory::sellPrice(bag(), items().at(item));
}

std::int32_t ShopTrade::maxPurchase(GameSession& session, assets::ItemHandle item) const {
  const auto level = static_cast<std::int32_t>(session.partner().species().level);
  const game::inventory::Buyer buyer{
      .partnerIsBaby =
          !counter_->atStall() &&
          std::ranges::contains(
              counter_->desc_.inventory->parts().catalog.useRules().shopDiscountLevels, level)};
  const std::int32_t most = game::inventory::maxPurchase(bag(), items(), item, buyer);
  // createItemMenuAmountBox: the recycle shop sells no more than it holds.
  return counter_->recycling() ? std::min(most, counter_->recycleStock_.count(item)) : most;
}

std::int32_t ShopTrade::money() const {
  return bag().money();
}

std::int32_t ShopTrade::maxMoney() const {
  return bag().rules().maxMoney;
}

const assets::ItemTable& ShopTrade::items() const {
  return counter_->desc_.inventory->items();
}

core::Result<game::inventory::Purchase>
ShopTrade::buy(GameSession& session, assets::ItemHandle item, std::int32_t amount) {
  if (!counter_->visit_) {
    return core::fail(std::string{messages::ShopClosed});
  }
  const bool recycling = counter_->recycling();
  RecycleStock& recycled = counter_->recycleStock_;
  if (recycling && amount > recycled.count(item)) {
    return core::fail(messages::formatMessage(messages::ShopAmountOutside, amount,
                                              items().at(item).id, recycled.count(item)));
  }
  auto bought = counter_->desc_.inventory->buy(session, item, amount, triggers(),
                                               counter_->atStall() ? ShopPricing::FullPrice
                                                                   : ShopPricing::BabyDiscount);
  if (bought && recycling) {
    recycled.sold(item, amount);
  }
  if (bought) {
    core::logDebug("[port:shop] tickItemMenuAmountBox (script_common.c:1457): bought {} x{} for "
                   "{}, saved {}",
                   items().at(item).id, amount, bought->paid, bought->saved);
  }
  return bought;
}

core::Result<std::int32_t> ShopTrade::sell(GameSession& session, assets::ItemHandle item,
                                           std::int32_t amount) {
  const std::optional<ShopVisit>& visit = counter_->visit_;
  if (!visit || visit->recycle) {
    return core::fail(std::string{messages::ShopClosed});
  }
  auto sold = game::inventory::sell(bag(), items(), item, amount);
  if (sold) {
    session.care().afterCommand();
    core::logDebug("[port:shop] tickItemMenuAmountBox (script_common.c:1457): sold {} x{} for {}",
                   items().at(item).id, amount, *sold);
  }
  return sold;
}

std::string ShopKeeperTalk::lineKey(std::int32_t line) const {
  const std::optional<ShopVisit>& visit = counter_->visit_;
  return visit ? lines_.keyOf(linesSection(*visit), line) : std::string{};
}

std::string ShopKeeperTalk::keeperLineKey(const ShopVisit& visit, std::int32_t line) {
  if (!counter_->sectionRules() || line < 0) {
    return {};
  }
  if (auto loaded = load(); !loaded) {
    core::logWarning("[port:shop] getShopkeeperLine (script_common.c:1174): {}",
                     loaded.error().message);
    return {};
  }
  return lines_.keyOf(linesSection(visit), line);
}

std::int32_t ShopKeeperTalk::linesSection(const ShopVisit& visit) const {
  const std::optional<ShopCounterRules>& rules = counter_->sectionRules();
  if (!rules) {
    return 0;
  }
  if (visit.ownerless) {
    return rules->ownerlessLinesSection;
  }
  // getShopkeeperLine: a species data/shops does not list talks with the first keeper's lines.
  const auto keeper = std::ranges::find(keepers_, visit.keeperSpecies);
  const auto place = keeper == keepers_.end() ? 0 : std::distance(keepers_.begin(), keeper);
  return rules->keeperLinesSection + static_cast<std::int32_t>(place);
}

core::Result<void> ShopKeeperTalk::load() {
  if (lines_.loaded() || files_ == nullptr) {
    return {};
  }
  auto shops = assets::loadShopTable(*files_);
  if (!shops) {
    return std::unexpected{shops.error()};
  }
  if (auto read = lines_.tryLoad(); !read) {
    return read;
  }
  keepers_ = std::move(shops->shopkeepers);
  return {};
}

} // namespace dwe::session
