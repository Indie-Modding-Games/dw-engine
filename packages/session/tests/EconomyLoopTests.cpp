#include <CardMarket.hpp>
#include <CardMarketRules.hpp>
#include <CardTable.hpp>
#include <FairTrades.hpp>
#include <FileSystem.hpp>
#include <Inventory.hpp>
#include <InventoryCards.hpp>
#include <InventoryMeritShop.hpp>
#include <InventoryShop.hpp>
#include <ItemTable.hpp>
#include <ItemTrader.hpp>
#include <Ruleset.hpp>
#include <TestSupportUserAssets.hpp>

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <filesystem>
#include <optional>
#include <string_view>

#include "CardMarketRig.hpp"
#include "EconomyLoops.hpp"
#include "ExtractedPacks.hpp"

using dwe::session::testing::EconomyLoop;
using dwe::session::testing::EconomyShops;
using dwe::session::testing::errorOf;
using dwe::session::testing::itemLoops;
using dwe::session::testing::profitable;
using dwe::session::testing::shownLoops;

namespace {

// What the original's shops sell at an item's value.
constexpr std::array<std::string_view, 31> ShopItems{
    "sm_recovery", "med_recovery", "lrg_recovery", "sup_recovery", "mp_floppy",   "medium_mp",
    "large_mp",    "double_flop",  "various",      "omnipotent",   "protection",  "restore",
    "sup_restore", "off_disk",     "def_disk",     "hispeed_dsk",  "auto_pilot",  "port_potty",
    "meat",        "giant_meat",   "enemy_repel",  "enemy_bell",   "rest_pillow", "health_shoe",
    "omni_disk",   "s_off_disk",   "s_def_disk",   "s_speed_disk", "dv_chip_a",   "dv_chip_d",
    "dv_chip_e"};

struct ScriptPrice {
  std::string_view item;
  std::int32_t price = 0;
};

// What the scripts' stalls, clinic and vending machine ask for the rest.
constexpr std::array<ScriptPrice, 5> ScriptItems{{{"supercarrot", 500},
                                                  {"hawk_radish", 500},
                                                  {"digimushrm", 600},
                                                  {"bandage", 400},
                                                  {"medicine", 1200}}};

// The card machine asks 100 bits and gives a card of each rarity this often (script 219).
constexpr double MachinePrice = 100;
constexpr std::array<double, 5> MachineOdds{0.0094, 0.0196, 0.0717, 0.1996, 0.6998};

// The treasure hunter's fifty digs for 1000 bits, by prize.
constexpr double HunterPrice = 1000;
constexpr double HunterDigs = 50;
constexpr std::array<ScriptPrice, 12> HunterPrizes{{{"sup_recovery", 10},
                                                    {"restore", 3},
                                                    {"omnipotent", 4},
                                                    {"protection", 4},
                                                    {"large_mp", 10},
                                                    {"s_off_disk", 4},
                                                    {"s_def_disk", 4},
                                                    {"s_speed_disk", 4},
                                                    {"omni_disk", 4},
                                                    {"koga_laws", 1},
                                                    {"flamingwing", 1},
                                                    {"torn_tatter", 1}}};

constexpr double Percent = 100;

struct Economy {
  dwe::ruleset::Ruleset rules;
  dwe::assets::ItemTable items;
  dwe::assets::CardTable cards;
  dwe::game::inventory::Inventory inventory;

  [[nodiscard]] std::int32_t sold(std::string_view item) const {
    const auto handle = items.handleOf(item);
    REQUIRE_MESSAGE(handle.has_value(), "no item " << item);
    return dwe::game::inventory::sellPrice(inventory, items.at(*handle));
  }
  // The bits a point of merit is worth, spent on the item that sells best for it.
  [[nodiscard]] double bitsPerMerit() const {
    double best = 0;
    for (const auto& offer : dwe::game::inventory::meritOffers(inventory, items, 0)) {
      const dwe::assets::ItemEntry& item = items.at(offer.item);
      if (item.droppable == 1) {
        best = std::max(best, static_cast<double>(sold(item.id)) / offer.price);
      }
    }
    return best;
  }
  [[nodiscard]] double merit(std::int32_t rarity) const {
    const auto card = std::ranges::find_if(cards.cards, [rarity](const auto& entry) {
      return entry.index > 0 && entry.rarity == rarity;
    });
    REQUIRE(card != cards.cards.end());
    return card->meritValue;
  }
  // The most bits a card gives, sold or handed in for merit.
  [[nodiscard]] double cardWorth(std::int32_t rarity) const {
    return std::max(cards.prices.at(static_cast<std::size_t>(rarity)) / 2.0,
                    merit(rarity) * bitsPerMerit());
  }
  // Every card of the draw sold, or every one handed in.
  [[nodiscard]] double drawWorth(const std::array<double, 5>& odds) const {
    double bits = 0;
    double points = 0;
    for (std::size_t rarity = 0; rarity < odds.size(); ++rarity) {
      bits += odds.at(rarity) * cards.prices.at(rarity) / 2.0;
      points += odds.at(rarity) * merit(static_cast<std::int32_t>(rarity));
    }
    return std::max(bits, points * bitsPerMerit());
  }
  template <class T>
  [[nodiscard]] T read(std::string_view section,
                       dwe::core::Result<T> (*parse)(const dwe::ruleset::Section&)) const {
    const dwe::ruleset::Section* found = rules.section(section);
    REQUIRE(found != nullptr);
    auto parsed = parse(*found);
    REQUIRE_MESSAGE(parsed.has_value(), errorOf(parsed));
    return std::move(*parsed);
  }
};

dwe::game::inventory::Inventory withoutFairTrades(const dwe::ruleset::Ruleset& rules) {
  namespace inventory = dwe::game::inventory;
  const dwe::ruleset::Section* section = rules.section(inventory::SectionName);
  REQUIRE(section != nullptr);
  auto read = inventory::parseInventoryRules(*section);
  REQUIRE_MESSAGE(read.has_value(), errorOf(read));
  read->fairTrades = {};
  auto stacking = inventory::stackingRules().create(*section, inventory::StackingPath);
  REQUIRE_MESSAGE(stacking.has_value(), errorOf(stacking));
  return inventory::Inventory{std::move(*read), std::move(*stacking)};
}

Economy economyOf(const dwe::assets::VirtualFileSystem& files) {
  auto rules = dwe::ruleset::loadRuleset(files, dwe::ruleset::OriginalRuleset);
  REQUIRE_MESSAGE(rules.has_value(), errorOf(rules));
  auto items = dwe::assets::loadItemTable(files);
  REQUIRE_MESSAGE(items.has_value(), errorOf(items));
  auto cards = dwe::assets::loadCardTable(files);
  REQUIRE_MESSAGE(cards.has_value(), errorOf(cards));
  REQUIRE(cards->has_value());
  auto inventory = dwe::game::inventory::inventoryFromRuleset(*rules);
  REQUIRE_MESSAGE(inventory.has_value(), errorOf(inventory));
  return {.rules = std::move(*rules),
          .items = std::move(*items),
          .cards = std::move(**cards),
          .inventory = std::move(*inventory)};
}

// The shops' items with a young partner's discount, the scripts' own prices, and everything a pack
// adds, which any shop may sell.
EconomyShops shopsOf(const Economy& economy) {
  EconomyShops shops;
  shops.sold = [&economy](const std::string& item) { return economy.sold(item); };
  const std::int32_t discount = economy.inventory.rules().shop.babyDiscountPercent;
  for (const dwe::assets::ItemEntry& item : economy.items.entries()) {
    if (item.value > 0 && (!item.originalIndex || std::ranges::contains(ShopItems, item.id))) {
      shops.bought[item.id] = item.value * discount / 100;
    }
  }
  for (const ScriptPrice& priced : ScriptItems) {
    shops.bought[std::string{priced.item}] = priced.price;
  }
  const auto trader =
      economy.read(dwe::session::ItemTraderSection, dwe::session::readItemTraderRules);
  for (const auto& table : trader.tables) {
    for (const dwe::session::TradeOffer& trade : table) {
      shops.trades.push_back({.give = trade.give, .get = trade.get});
    }
  }
  return shops;
}

std::array<double, 5> packOdds(const dwe::game::inventory::CardRules& rules) {
  std::array<double, 5> odds{};
  std::int32_t below = 0;
  for (std::size_t rarity = 0; rarity < odds.size(); ++rarity) {
    const std::int32_t next = rarity < rules.pack.rarityBelow.size()
                                  ? rules.pack.rarityBelow.at(rarity)
                                  : rules.pack.rarityRoll;
    odds.at(rarity) = static_cast<double>(next - below) / rules.pack.rarityRoll;
    below = next;
  }
  return odds;
}

std::vector<EconomyLoop> cardLoops(const Economy& economy) {
  const auto rules = economy.read("cards", dwe::game::inventory::parseCardRules);
  const auto market = economy.read(dwe::game::card_market::CardMarketSectionName,
                                   dwe::game::card_market::parseCardMarketRules);
  std::vector<EconomyLoop> loops{
      {.path = "card machine", .cost = MachinePrice, .gain = economy.drawWorth(MachineOdds)}};
  for (const auto& pack : market.packs) {
    if (pack.original) {
      loops.push_back({.path = "original pack",
                       .cost = static_cast<double>(pack.price),
                       .gain = rules.pack.draws * economy.drawWorth(packOdds(rules))});
    }
  }
  for (std::int32_t rarity = 0; rarity < 5; ++rarity) {
    loops.push_back(
        {.path = std::format("a card of rarity {}", rarity),
         .cost = static_cast<double>(economy.cards.prices.at(static_cast<std::size_t>(rarity))),
         .gain = economy.cardWorth(rarity)});
  }
  return loops;
}

double worth(const dwe::game::card_market::PerRarity& odds,
             const dwe::game::card_market::PerRarity& bits) {
  double total = 0;
  for (std::size_t rarity = 0; rarity < odds.size(); ++rarity) {
    total += odds.at(rarity) / Percent * bits.at(rarity);
  }
  return total;
}

// More than a pack can give: every card a spare, and the luck's S and SS on top of the odds.
double mostOf(const dwe::game::card_market::PackRoll& roll,
              const dwe::game::card_market::PerRarity& bits) {
  double total = 0;
  for (const auto& slot : roll.slots) {
    total += slot.count * worth(slot.odds, bits);
  }
  double s = roll.lastS / Percent;
  double ss = roll.lastSs / Percent;
  if (roll.pity) {
    s += 1.0 / roll.pity->sWithin;
    ss += 1.0 / roll.pity->ssSureAt;
  }
  return total + s * bits.at(2) + ss * bits.at(3) + std::max(0.0, 1 - s - ss) * bits.at(1);
}

} // namespace

TEST_CASE("the loop finder follows every trade to what the last item sells for") {
  EconomyShops shops{.bought = {{"carrot", 100}, {"herb", 50}},
                     .trades = {{.give = "carrot", .get = "gem"},
                                {.give = "gem", .get = "crown"},
                                {.give = "crown", .get = "carrot"}},
                     .sold = [](const std::string& item) {
                       return item == "crown" ? 120 : item == "gem" ? 90 : 20;
                     }};
  CHECK(itemLoops(shops).size() == 4);
  const auto found = profitable(itemLoops(shops));
  REQUIRE(found.size() == 1);
  CHECK(found.front().path == "carrot > gem > crown");
  CHECK(found.front().profit() == 20);
  shops.bought["carrot"] = 120;
  CHECK(profitable(itemLoops(shops)).empty());
}

TEST_CASE("the spare copies of a card pack never pay for it") {
  const dwe::session::testing::CardMarketRig rig;
  const dwe::game::card_market::CardMarketRules& market = rig.market->rules();
  for (const auto& shop : market.shops) {
    for (const auto& offer : shop.packs) {
      const auto& pack = market.packs.at(offer.pack);
      if (pack.original || offer.price == 0) {
        continue;
      }
      const double most = mostOf(market.rolls.at(pack.roll), market.spares.bits);
      CHECK_MESSAGE(most < offer.price, pack.id);
      if (offer.box) {
        // The box's shiny S on top.
        CHECK_MESSAGE(most * offer.box->packs + market.spares.bits.at(2) < offer.box->price,
                      pack.id);
      }
    }
  }
  // Nor does a card chosen for points sell for what the spare ones would have.
  for (std::size_t given = 0; given < dwe::game::card_market::Rarities; ++given) {
    for (std::size_t chosen = 0; chosen < dwe::game::card_market::Rarities; ++chosen) {
      CHECK(market.spares.points.at(given) * market.spares.bits.at(chosen) <
            market.spares.bits.at(given) * market.exchange.at(chosen));
    }
  }
}

TEST_CASE("the user's disc, extracted: no shop, trade or exchange can be repeated for a profit") {
  const std::optional<std::filesystem::path> content = dwe::test_support::userContent();
  if (!content) {
    MESSAGE("DWE_CONTENT is not set: skipping the profit loops on extracted content");
    return;
  }
  const dwe::assets::DiskFileSystem disk;
  const auto files = dwe::session::testing::mountExtracted(disk, *content);
  const Economy economy = economyOf(files);
  for (const auto& prices :
       {economy.inventory.rules().fairTrades.sell, economy.inventory.rules().fairTrades.merit}) {
    for (const auto& price : prices) {
      CHECK_MESSAGE(economy.items.handleOf(price.item).has_value(), price.item);
    }
  }
  const auto items = itemLoops(shopsOf(economy));
  CHECK(items.size() > ShopItems.size() + ScriptItems.size());
  CHECK_MESSAGE(profitable(items).empty(), shownLoops(profitable(items)));
  const auto cards = cardLoops(economy);
  CHECK_MESSAGE(profitable(cards).empty(), shownLoops(profitable(cards)));

  // The original's own prices, which Classic Enhanced keeps, do have loops: the finder sees them.
  Economy original = economyOf(files);
  original.inventory = withoutFairTrades(original.rules);
  CHECK_FALSE(profitable(itemLoops(shopsOf(original))).empty());
  CHECK_FALSE(profitable(cardLoops(original)).empty());

  // The two known small ones: the hunter takes three days, and the collector pays 1500 for card 30,
  // which a shop has for 500 only when it is among the six of the day.
  double hunter = 0;
  for (const ScriptPrice& prize : HunterPrizes) {
    hunter += economy.sold(prize.item) * prize.price / HunterDigs;
  }
  CHECK(hunter - HunterPrice < 50);
}
