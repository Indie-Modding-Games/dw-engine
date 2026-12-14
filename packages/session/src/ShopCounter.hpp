#pragma once

#include <CoreError.hpp>
#include <EntryClass.hpp>
#include <InventoryShop.hpp>
#include <ItemTable.hpp>
#include <MapHeadLineKeys.hpp>
#include <SectionRules.hpp>
#include <ShopStall.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::assets {
class VirtualFileSystem;
} // namespace dwe::assets

namespace dwe::session {

class InventoryAdapter;
class StoryAdapter;

// The ruleset section of the shop counter (rules/<id>/shop.yaml).
inline constexpr std::string_view ShopSection = "shop";

// What the shopkeeper says at each step, as the line numbers of its MAPHEAD lines
// (script_common.c: openShop, showShopkeeperTextbox).
struct ShopLines {
  std::int32_t greeting = 0;
  std::int32_t nothingToSell = 0;
  std::int32_t choices = 0;
  std::int32_t farewellAfterTrade = 0;
  std::int32_t farewell = 0;
  std::int32_t bits = 0;
  std::int32_t buyPrompt = 0;
  std::int32_t sellPrompt = 0;
  std::int32_t thanks = 0;
  std::int32_t anythingElse = 0;
  std::int32_t discount = 0;
  // The recycle shop's choice (buy or leave) and what it says once it has nothing left
  // (script_menu.c: openRecycleShop).
  std::int32_t recycleChoices = 0;
  std::int32_t soldOut = 0;
};

struct ShopCounterRules {
  // getShopkeeperLine: a shopkeeper's lines are this MAPHEAD section plus its place in
  // data/shops' shopkeepers; a shop without an owner talks with the ownerless section.
  std::int32_t keeperLinesSection = 0;
  std::int32_t ownerlessLinesSection = 0;
  // script_interp.c: CALL_ROUTINE 8 opens the recycle shop instead while this trigger is set.
  std::int32_t recycleTrigger = 0;
  // RECYCLABLE_ITEMS: the items a lost battle hands to the recycle shop (handleItemLoss), which
  // keeps up to recycleMax of each.
  assets::EntryClass recyclable;
  std::int32_t recycleMax = 0;
  // tickItemMenuAmountBox: the alternative button moves the amount by this much.
  std::int32_t amountStep = 0;
  ShopLines lines;
  std::vector<ShopStall> stalls{};
};

core::Result<ShopCounterRules> readShopCounterRules(const ruleset::Section& section);

// Who keeps the shop the story opens: the NPC whose script variable 254 names it, by species.
struct ShopVisit {
  // No owner (variable 254 is 0xFF): the ownerless lines.
  bool ownerless = false;
  // The keeper's species id; one data/shops does not list talks with the first keeper's lines.
  std::string keeperSpecies;
  // The recycle shop (openRecycleShop): it sells back what lost battles took, and buys nothing.
  bool recycle = false;
  // The shop section's stall the visit opens (StallRoutine), which only sells its own items.
  std::optional<std::size_t> stall = std::nullopt;
};

struct ShopCounterDesc {
  // The mounted packs, for data/shops and script/maphead; they must outlive the counter.
  const assets::VirtualFileSystem* files = nullptr;
  // MAPHEAD's line tables the game's systems share; without one, a read of their own.
  std::shared_ptr<MapHeadLineCache> lineCache = nullptr;
  // The bag and the story's stock triggers; they must outlive the counter.
  InventoryAdapter* inventory = nullptr;
  StoryAdapter* story = nullptr;
};

class ShopCounter;

// The story's triggers as the stock of the shop (shopFillBuyItemList), and the items it also sells
// while the extra stock says so (the poop cleanup's kit; not the recycle shop).
class StoryStock final : public game::inventory::StockTriggers {
public:
  explicit StoryStock(const StoryAdapter* story) : story_(story) {}

  [[nodiscard]] bool isSet(std::int32_t trigger) const override;
  [[nodiscard]] bool stocksExtra(const assets::ItemEntry& item) const override;
  void setExtra(std::function<bool(const assets::ItemEntry&)> stocked) {
    extra_ = std::move(stocked);
  }

private:
  const StoryAdapter* story_ = nullptr;
  std::function<bool(const assets::ItemEntry&)> extra_;
};

// The recycle shop's stock, by item id (SCRIPT_STATE smth[6 + recycle id]; saved, a save without it
// starts empty), and its items as stock triggers: an item is in stock while the shop holds some
// (fillRecycleShopItemList).
class RecycleStock final : public game::save::SectionSerializer,
                           public game::inventory::StockTriggers {
public:
  explicit RecycleStock(const ShopCounter* counter) : counter_(counter) {}

  [[nodiscard]] core::Result<core::YamlNode> write() const override;
  core::Result<void> read(const core::YamlNode& state) override;
  core::Result<void> readMissing() override;
  [[nodiscard]] bool isSet(std::int32_t trigger) const override;

  void clear() { recycled_.clear(); }
  // How many of an item the recycle shop holds.
  [[nodiscard]] std::int32_t count(assets::ItemHandle item) const;
  // handleItemLoss (script_common.c:1357): the recyclable items a lost battle took go to the
  // recycle shop.
  void recycleLost(const std::vector<game::inventory::Stack>& lost);
  // tickItemMenuAmountBox: the recycle shop gives up what it sold.
  void sold(assets::ItemHandle item, std::int32_t amount);

private:
  const ShopCounter* counter_ = nullptr;
  std::map<std::string, std::int32_t, std::less<>> recycled_;
};

// The trades of the open visit through the bag: the stock, the prices and the purchases and sales.
class ShopTrade {
public:
  explicit ShopTrade(ShopCounter* counter) : counter_(counter) {}

  // The open visit's stock: the story's stock triggers, or the recycle shop's items.
  [[nodiscard]] std::vector<game::inventory::ShopOffer> stock() const;
  [[nodiscard]] std::vector<game::inventory::SaleOffer> saleOffers() const;
  // The price the shop shows: the full price, even for a baby partner (createItemMenuAmountBox).
  [[nodiscard]] std::int32_t shownBuyPrice(assets::ItemHandle item) const;
  [[nodiscard]] std::int32_t sellPrice(assets::ItemHandle item) const;
  [[nodiscard]] std::int32_t maxPurchase(GameSession& session, assets::ItemHandle item) const;
  [[nodiscard]] std::int32_t money() const;
  [[nodiscard]] std::int32_t maxMoney() const;
  // How many of an item the bag holds, all its stacks.
  [[nodiscard]] std::int32_t owned(assets::ItemHandle item) const;
  [[nodiscard]] const assets::ItemTable& items() const;

  core::Result<game::inventory::Purchase> buy(GameSession& session, assets::ItemHandle item,
                                              std::int32_t amount);
  core::Result<std::int32_t> sell(GameSession& session, assets::ItemHandle item,
                                  std::int32_t amount);

private:
  [[nodiscard]] const game::inventory::StockTriggers& triggers() const;
  [[nodiscard]] game::inventory::Inventory& bag() const;

  ShopCounter* counter_ = nullptr;
};

// What the shopkeepers say: their MAPHEAD lines (getShopkeeperLine) and data/shops' keepers, read
// on the first visit.
class ShopKeeperTalk {
public:
  ShopKeeperTalk(const ShopCounter* counter, const assets::VirtualFileSystem* files,
                 std::shared_ptr<MapHeadLineCache> cache)
      : counter_(counter), files_(files), lines_(files, std::move(cache)) {}

  core::Result<void> load();
  // The MAPHEAD section of a visit's keeper.
  [[nodiscard]] std::int32_t linesSection(const ShopVisit& visit) const;
  // The text key of a line of the open visit's keeper (getShopkeeperLine); empty when MAPHEAD's
  // listing does not have it.
  [[nodiscard]] std::string lineKey(std::int32_t line) const;
  // The text key of a line of a keeper without opening a visit (getShopkeeperLine for the money
  // box, script_common.c: createShopBitsBox); empty without a shop section or MAPHEAD's line.
  [[nodiscard]] std::string keeperLineKey(const ShopVisit& visit, std::int32_t line);

private:
  const ShopCounter* counter_ = nullptr;
  const assets::VirtualFileSystem* files_ = nullptr;
  std::vector<std::string> keepers_;
  MapHeadLineKeys lines_;
};

// The shop the story opens (script_interp.c: CALL_ROUTINE 8 -> script_common.c: openShop): it
// holds the open visit until the game's shop screen closes it, and trades through the bag with the
// story's stock triggers (trade). The story waits while a visit is open.
class ShopCounter final : public SectionSystem<ShopCounterRules> {
public:
  explicit ShopCounter(ShopCounterDesc desc);

  // The recycle shop's stock is saved; a save without it starts empty.
  core::Result<void> addSaveSections(game::save::SaveSections& sections) override;
  core::Result<void> startNewGame(GameSession& session) override;

  void open(ShopVisit visit);
  void close();
  [[nodiscard]] const std::optional<ShopVisit>& visit() const { return visit_; }
  [[nodiscard]] bool available() const { return sectionRules().has_value(); }
  [[nodiscard]] const ShopCounterRules& rules() const;
  // Whether the recycle shop opens instead (its trigger is set).
  [[nodiscard]] bool recycles() const;
  // Whether the open visit is the recycle shop's.
  [[nodiscard]] bool recycling() const { return visit_ && visit_->recycle; }
  // Whether the open visit is a stall's.
  [[nodiscard]] bool atStall() const { return visit_ && visit_->stall; }

  template <class Self>
  [[nodiscard]] auto& storyStock(this Self& self) {
    return std::forward_like<Self&>(self.storyStock_);
  }
  template <class Self>
  [[nodiscard]] auto& recycleStock(this Self& self) {
    return std::forward_like<Self&>(self.recycleStock_);
  }
  template <class Self>
  [[nodiscard]] auto& trade(this Self& self) {
    return std::forward_like<Self&>(self.trade_);
  }
  template <class Self>
  [[nodiscard]] auto& talk(this Self& self) {
    return std::forward_like<Self&>(self.talk_);
  }

private:
  friend class RecycleStock;
  friend class ShopTrade;
  friend class ShopKeeperTalk;

  ShopCounterDesc desc_;
  std::optional<ShopVisit> visit_;
  StoryStock storyStock_{desc_.story};
  RecycleStock recycleStock_{this};
  StallStock stallStock_;
  ShopTrade trade_{this};
  ShopKeeperTalk talk_{this, desc_.files, desc_.lineCache};
};

} // namespace dwe::session
