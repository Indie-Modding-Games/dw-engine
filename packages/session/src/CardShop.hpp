#pragma once

#include <CardsAdapter.hpp>
#include <CoreError.hpp>
#include <FieldItemsAdapter.hpp>
#include <InventoryCardShop.hpp>
#include <MapHeadLineKeys.hpp>
#include <SectionRules.hpp>

#include <cstddef>
#include <cstdint>
#include <functional>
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

// The ruleset section of the card shop (rules/<id>/card_shop.yaml).
inline constexpr std::string_view CardShopSection = "card_shop";

// What the keeper says, as line numbers of the shop's MAPHEAD section (shop/script_menu.c:
// openBuyCardMenu, openSellCardMenu): the stock of the day over the buy list, that there is none
// left, and the question over the sell list.
struct CardShopLines {
  std::int32_t today = 0;
  std::int32_t soldOut = 0;
  std::int32_t sellPrompt = 0;
};

struct CardShopRules {
  game::inventory::CardStockRules stock;
  // createItemMenuAmountBox: the shop pays the price divided by this (CARD_PRICES >> 1).
  std::int32_t sellDivisor = 0;
  // showMapHeadTextbox(..., 0x4d3): the section of the keeper's lines and the pack's.
  std::int32_t linesSection = 0;
  CardShopLines lines;
  // createSingleCardShopMenu: the "is it OK?" box, a line of another section.
  std::int32_t confirmSection = 0;
  std::int32_t confirmLine = 0;
  // createSingleCardShopMenu: a slot that cannot be bought fails with this sound.
  SoundCue failSound;
  // playShopSoundOnlyInSavannah (MAIN_D_801345C0): a trade plays this sound, only on this map.
  std::string tradeMap;
  SoundCue tradeSound;
  // The price of a pack the card shop's script charges (script 126: `money >= 500`, then
  // reduce_money(500) before routine 14); 0 (left out) turns the bulk purchase off.
  std::int32_t packPrice = 0;
};

core::Result<CardShopRules> readCardShopRules(const ruleset::Section& section);

// What routine 14 opens (script_interp.c:436): a pack of cards (rollCardPack), the buy menu
// (openBuyCardMenu, trigger 4) or the sell menu (openSellCardMenu, trigger 3).
enum class CardShopKind : std::uint8_t { Pack, Buy, Sell };

struct CardShopDesc {
  // The mounted packs, for script/maphead; they must outlive the shop.
  const assets::VirtualFileSystem* files = nullptr;
  // MAPHEAD's line tables the game's systems share; without one, a read of their own.
  std::shared_ptr<MapHeadLineCache> lineCache = nullptr;
  // The player's cards and the bag's money; they must outlive the shop.
  CardsAdapter* cards = nullptr;
  InventoryAdapter* inventory = nullptr;
};

// A card of the bulk purchase's summary: how many copies the packs gave, and whether the player
// held none before them.
struct PackSummaryRow {
  std::int32_t card = 0;
  std::int32_t count = 0;
  bool isNew = false;
};

// The cards of some packs grouped by card, in card order.
[[nodiscard]] std::vector<PackSummaryRow> summarizePacks(const std::vector<PackCard>& drawn);

class CardShop;

// The shop's counter: the stock a new day rolls (SCRIPT_STATE smth[0..5], the shop's save section),
// one card bought from it and copies sold back.
class CardCounter final : public game::save::SectionSerializer {
public:
  explicit CardCounter(CardShop* shop) : shop_(shop) {}

  [[nodiscard]] core::Result<core::YamlNode> write() const override;
  core::Result<void> read(const core::YamlNode& state) override;
  // A save without the stock gets a new one once loaded.
  core::Result<void> readMissing() override;

  [[nodiscard]] const std::vector<std::int32_t>& stock() const { return stock_; }
  // Replaces the stock, as a save holds it.
  void setStock(std::vector<std::int32_t> stock) { stock_ = std::move(stock); }
  // A new stock from the session's generator; nothing without the rules or a session.
  void roll();
  // A new game's stock, and a loaded game's when its save had none.
  void restock();
  void rollIfMissing();

  [[nodiscard]] const game::inventory::CardCollection& cards() const;
  [[nodiscard]] std::int32_t money() const;
  [[nodiscard]] std::int32_t maxMoney() const;

  // hasAnyCardToBuy: the stock as the buy list shows it.
  [[nodiscard]] std::vector<game::inventory::CardOffer> offers() const;
  // tickSingleCardShop's yes: the card of the slot is bought (one copy, its price paid) and the
  // slot is sold. False, changing nothing, for a slot that cannot be bought.
  bool buy(std::size_t slot);

  // shopFillSellCardList: the sell list.
  [[nodiscard]] std::vector<std::optional<game::inventory::CardSaleRow>> saleRows() const;
  // What the shop pays for one copy of the card.
  [[nodiscard]] std::optional<std::int32_t> sellPrice(std::int32_t card) const;
  // tickItemMenuAmountBox's confirm: `count` copies go and their price is paid, up to the most
  // money. False, changing nothing, for copies the player does not hold.
  bool sell(std::int32_t card, std::int32_t count);

private:
  CardShop* shop_ = nullptr;
  std::vector<std::int32_t> stock_;
  // A save without the stock: it is rolled once the game is loaded.
  bool rollAfterLoad_ = false;
};

// The packs of cards: rollCardPack's draws and the bulk purchase.
class CardPacks {
public:
  explicit CardPacks(CardShop* shop) : shop_(shop) {}

  // rollCardPack: how many cards a pack gives, and one of them (the copy goes to the player and
  // variable 249 names its Digimon for the line).
  [[nodiscard]] std::int32_t packDraws() const;
  // `draw` counts the pack's cards from 0.
  std::optional<PackCard> drawPackCard(std::int32_t draw = 0);

  // Whether the last card of a pack is one the player never had: asked at each draw, for the shops
  // of card packs (CardMarket). Never by default, as in the original.
  void setAlwaysNew(std::function<std::int32_t()> cards) { alwaysNew_ = std::move(cards); }

  // The bulk purchase (an engine improvement, the bulk_trades option): whether routine 14 lets the
  // player open more packs at once.
  void setBulkPacks(bool enabled) { bulkPacks_ = enabled; }
  [[nodiscard]] bool bulkPacks() const;
  // The most packs one order opens: the one the script has paid and one more per pack price the
  // money still covers.
  [[nodiscard]] std::int32_t packLimit() const;
  // Opens `packs` packs (clamped to 1..packLimit) exactly as that many single purchases would: for
  // each pack after the first (paid by the script) the price, then the pack's draws in order.
  std::vector<PackCard> openPacks(std::int32_t packs);

private:
  CardShop* shop_ = nullptr;
  bool bulkPacks_ = false;
  std::function<std::int32_t()> alwaysNew_;
};

// What the keeper says and the shop's sounds.
class CardShopTalk {
public:
  CardShopTalk(const CardShop* shop, const assets::VirtualFileSystem* files,
               std::shared_ptr<MapHeadLineCache> cache)
      : shop_(shop), lines_(files, std::move(cache)) {}

  void load() { lines_.load("cards"); }
  // The sound of a slot that cannot be bought, and the one a trade plays on the trade sound's map.
  void playFailSound();
  void playTradeSound(std::string_view mapId);
  // The text key of a line of the shop's section, and of the "is it OK?" box (resolveMapHeadEntry);
  // empty when MAPHEAD's listing does not have it.
  [[nodiscard]] std::string lineKey(std::int32_t line) const;
  [[nodiscard]] std::string confirmKey() const;

private:
  const CardShop* shop_ = nullptr;
  MapHeadLineKeys lines_;
};

// The card shop the story opens (CALL_ROUTINE 14): the stock of the day and its buy and sell lists
// (counter), the packs (packs) and the keeper's lines (talk). The game's screen shows the visit and
// closes it.
class CardShop final : public SectionSystem<CardShopRules> {
public:
  explicit CardShop(CardShopDesc desc);

  // A save without the section gets a new stock once loaded.
  core::Result<void> addSaveSections(game::save::SaveSections& sections) override;
  // script_interp.c: initializeScripts runs a new day, which rolls the first stock.
  core::Result<void> startNewGame(GameSession& session) override;
  void tick(GameSession& session, const ruleset::ClockAdvance& advance) override;
  void afterLoad(GameSession& session) override;

  // dailyPStatTrigger: each new day rolls the stock again (the calendar calls it).
  void startNewDays(std::int32_t days);

  // Opens a visit; false (nothing opens) without the rules or the cards.
  bool open(CardShopKind kind);
  void close() { visit_.reset(); }
  [[nodiscard]] const std::optional<CardShopKind>& visit() const { return visit_; }
  [[nodiscard]] bool available() const;
  [[nodiscard]] const CardShopRules& rules() const;

  template <class Self>
  [[nodiscard]] auto& counter(this Self& self) {
    return std::forward_like<Self&>(self.counter_);
  }
  template <class Self>
  [[nodiscard]] auto& packs(this Self& self) {
    return std::forward_like<Self&>(self.packs_);
  }
  template <class Self>
  [[nodiscard]] auto& talk(this Self& self) {
    return std::forward_like<Self&>(self.talk_);
  }

private:
  friend class CardCounter;
  friend class CardPacks;
  friend class CardShopTalk;

  CardShopDesc desc_;
  std::optional<CardShopKind> visit_;
  // The session whose generator the rolls use: the last one that ticked, loaded or started a game.
  GameSession* session_ = nullptr;
  CardCounter counter_{this};
  CardPacks packs_{this};
  CardShopTalk talk_{this, desc_.files, desc_.lineCache};
};

} // namespace dwe::session
