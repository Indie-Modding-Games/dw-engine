#include "CardMarketSettings.hpp"

#include <CardDeckShelf.hpp>
#include <CardMarketAlbum.hpp>
#include <CardShop.hpp>
#include <InventoryCards.hpp>
#include <NameKeys.hpp>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>

#include "CardMarketMenu.hpp"
#include "MarketCards.hpp"
#include "card_duel/CardDuelBoardSettings.hpp"

namespace dwe::app {
namespace {

namespace market = game::card_market;
using screens::ScreenSettings;

constexpr std::array<std::string_view, 11> ViewNames{"closed",  "buy",    "pack",    "odds",
                                                     "opening", "opened", "haul",    "sell",
                                                     "album",   "card",   "complete"};
constexpr std::array<std::string_view, 8> NoteNames{
    "", "no_money", "empty_spares", "won_only", "no_stock", "no_points", "exchanged", "in_deck"};
constexpr std::array<std::string_view, 5> StageNames{"sealed", "torn", "backs", "shown", "shown"};
constexpr std::array<std::string_view, 3> FocusNames{"cards", "bits", "points"};
constexpr double Percent = 100;
constexpr double Tenths = 10;

// The menu being written and where to.
struct Page {
  ScreenSettings& out;
  const CardMarketMenu& menu;
  const CardMarketSources& sources;
  const session::CardMarket& shop = menu.market();
  const market::CardMarketRules& rules = shop.rules();

  void number(std::string_view name, double value) const {
    addSetting(out, std::format("card_market.{}", name), value);
  }
  void flag(std::string_view name, bool value) const {
    out.push_back({.name = std::format("card_market.{}", name), .value = value});
  }
  void text(std::string_view name, std::string_view value) const {
    addTextSetting(out, std::format("card_market.{}", name), value);
  }
  void byRarity(std::string_view name, const market::PerRarity& values) const {
    for (std::size_t rarity = 0; rarity < values.size(); ++rarity) {
      number(std::format("{}.{}", name, rarity), values.at(rarity));
    }
  }

  [[nodiscard]] const market::ShopPack& offer() const {
    return shop.shop()->packs.at(menu.page().pack);
  }
  [[nodiscard]] const market::PackDef& pack() const { return rules.packs.at(offer().pack); }
  // The set whose luck the chosen pack moves.
  [[nodiscard]] std::optional<std::size_t> packSet() const {
    return pack().sets.size() == 1 ? std::optional{pack().sets.front()} : std::nullopt;
  }
};

void writeShop(const Page& page) {
  page.text("view", nameOf(ViewNames, page.menu.page().view));
  page.text("note", nameOf(NoteNames, page.menu.page().note));
  page.number("shop", page.shop.shop()->id);
  page.flag("deck", page.sources.decks != nullptr);
  page.flag("exchange", page.shop.shop()->exchange);
  page.number("money", page.shop.counter().money());
  page.number("points", page.shop.collection().state().points);
  page.number("keep", page.rules.spares.keep);
  page.text("place", page.sources.place);
  page.text("art", page.sources.packArt);
}

market::Progress progressOf(const Page& page, const market::PackDef& pack) {
  return pack.original ? page.shop.collection().originalProgress()
                       : market::packProgress(page.rules, pack, page.shop.collection().owned());
}

void writeShelf(const Page& page) {
  const auto& shelf = page.rules.shelf;
  page.number("shelf.size", shelf ? shelf->size : 0);
  page.number("shelf.left", page.shop.shelves().left().value_or(0));
  page.number("shelf.per_day", shelf ? shelf->perDay : 0);
  page.number("shelf.full_in", page.shop.shelves().fullIn());
}

void writeRack(const Page& page) {
  const auto& packs = page.shop.shop()->packs;
  page.number("pack.count", static_cast<double>(packs.size()));
  page.number("pack.cursor", static_cast<double>(page.menu.page().pack));
  for (std::size_t slot = 0; slot < packs.size(); ++slot) {
    const market::PackDef& shown = page.rules.packs.at(packs[slot].pack);
    const market::Progress progress = progressOf(page, shown);
    const std::string prefix = std::format("pack.{}.", slot);
    page.text(prefix + "id", shown.id);
    page.number(prefix + "price", packs[slot].price);
    page.number(prefix + "owned", progress.owned);
    page.number(prefix + "total", progress.total);
    page.number(prefix + "free", page.shop.counter().freePacks(packs[slot].pack));
  }
  page.number("amount.cursor", static_cast<double>(page.menu.page().amount));
  for (std::size_t amount = 0; amount < session::PackAmounts; ++amount) {
    const auto chosen = static_cast<session::PackAmount>(amount);
    const auto price = page.shop.counter().price(page.offer(), chosen);
    const std::string prefix = std::format("amount.{}.", amount);
    page.number(prefix + "packs", price ? session::MarketCounter::packs(page.offer(), chosen) : 0);
    page.number(prefix + "price", price.value_or(0));
    page.flag(prefix + "enough", price && *price <= page.shop.counter().money());
    page.flag(prefix + "in_stock", page.shop.counter().inStock(page.offer(), chosen));
  }
}

void writeLongRun(const Page& page, const market::LongRunOdds& odds) {
  for (std::size_t rarity = 0; rarity < market::Rarities; ++rarity) {
    page.number(std::format("long.pack.{}", rarity), std::round(odds.best.at(rarity) * Tenths));
    page.number(std::format("long.card.{}", rarity), std::round(odds.cards.at(rarity) * Tenths));
  }
}

void writeLuck(const Page& page, const session::SetRecord& record) {
  const market::PackRoll& roll = page.rules.rolls.at(page.pack().roll);
  const market::PackPity pity =
      page.packSet() ? roll.pity.value_or(market::PackPity{}) : market::PackPity{};
  page.number("luck.opened", record.counters.opened);
  page.number("luck.since_s", record.counters.sinceS);
  page.number("luck.s_within", pity.sWithin);
  page.number("luck.since_ss", record.counters.sinceSs);
  page.number("luck.ss_from", pity.ssRisesFrom);
  page.number("luck.ss_step", pity.ssStep);
  page.number("luck.ss_base", roll.lastSs);
  page.number("luck.ss_at", pity.ssSureAt);
  page.flag("luck.featured_sure", record.counters.featuredSure);
  page.number("luck.last.count", static_cast<double>(record.last.size()));
  for (std::size_t last = 0; last < record.last.size(); ++last) {
    page.number(std::format("luck.last.{}", last), static_cast<double>(record.last[last]));
  }
}

void writePack(const Page& page) {
  const std::optional<std::size_t> set = page.packSet();
  const session::SetRecord record =
      set ? page.shop.collection().setRecord(*set) : session::SetRecord{};
  page.number("always_new", page.pack().alwaysNew);
  const std::int32_t wins = page.pack().duelWins;
  page.number("duel_wins", wins);
  page.number("duels_won", wins > 0 ? page.shop.collection().duelWins(page.pack()) : 0);
  if (page.pack().original) {
    const auto draws = page.sources.originals->counter().cards().rules().pack.draws;
    page.number("size", draws);
    page.number("slot.count", 1);
    page.number("slot.0.count", draws);
    page.byRarity("slot.0.chance", page.shop.counter().originalOdds());
    page.byRarity("last", {});
    page.number("shiny_one_in", 0);
    writeLongRun(page, {});
  } else {
    const market::PackRoll& roll = page.rules.rolls.at(page.pack().roll);
    page.number("size", roll.size());
    page.number("slot.count", static_cast<double>(roll.slots.size()));
    for (std::size_t slot = 0; slot < roll.slots.size(); ++slot) {
      page.number(std::format("slot.{}.count", slot), roll.slots[slot].count);
      page.byRarity(std::format("slot.{}.chance", slot), roll.slots[slot].odds);
    }
    page.byRarity("last", market::lastCardOdds(roll, record.counters));
    page.number("shiny_one_in", roll.shinyOneIn);
    writeLongRun(page, page.sources.odds.at(page.pack().roll));
  }
  writeLuck(page, record);
}

std::size_t cursor(const Page& page, const std::vector<ShownCard>& cards) {
  switch (page.menu.page().view) {
  case MarketView::Card:
    return 0;
  case MarketView::Opening:
    return page.menu.opening().show().cursor;
  case MarketView::Sell:
    return cards.empty() ? 0 : page.menu.spares().cursor() - page.menu.spares().top();
  default:
    return page.menu.page().card;
  }
}

std::string originalName(const Page& page, std::int32_t card) {
  const assets::CardEntry* entry = page.sources.originals->counter().cards().table().find(card);
  if (entry == nullptr) {
    return {};
  }
  return !entry->name.empty()
             ? entry->name
             : screens::NameKeys{page.sources.species, nullptr, nullptr}.species(entry->digimon);
}

void writeFace(const Page& page, const std::string& prefix, const ShownCard& card) {
  addCardSettings(page.out, prefix, *page.sources.data, page.sources.look,
                  card.original ? -1 : card.card);
  const bool classic = card.original && card.card >= 0;
  if (classic) {
    addTextSetting(page.out, prefix + ".kind", "classic");
    addTextSetting(page.out, prefix + ".picture", std::format("/card/{:03}", card.card));
  }
  addTextSetting(page.out, prefix + ".name",
                 classic ? originalName(page, card.card) : std::string{});
}

// The copies in the deck in use; -1 for the original's cards, which no deck may have.
double copiesInUse(const Page& page, const ShownCard& card) {
  if (page.sources.decks == nullptr || page.sources.decks->empty() || card.original ||
      card.card < 0) {
    return -1;
  }
  const game::card_duel::NamedDeck& deck = page.sources.decks->decks()[page.sources.decks->inUse()];
  return game::card_duel::copiesIn(deck.cards, static_cast<game::card_duel::CardId>(card.card));
}

void writeCards(const Page& page) {
  const std::vector<ShownCard> cards = shownCards(page.menu);
  page.number("card.count", static_cast<double>(cards.size()));
  page.number("card.cursor", static_cast<double>(cursor(page, cards)));
  for (std::size_t slot = 0; slot < cards.size(); ++slot) {
    const ShownCard& card = cards[slot];
    const std::string prefix = std::format("card.{}.", slot);
    writeFace(page, std::format("card_market.card.{}", slot), card);
    page.number(prefix + "rarity", static_cast<double>(card.rarity));
    page.number(prefix + "copies", card.copies);
    page.number(prefix + "in_deck", copiesInUse(page, card));
    page.number(prefix + "count", card.count);
    page.number(prefix + "worth", card.bits);
    page.flag(prefix + "new", card.isNew);
    page.flag(prefix + "shiny", card.shiny);
    page.flag(prefix + "featured", card.featured);
    page.flag(prefix + "marked", card.marked);
  }
}

// Where the card up close comes from; no set for the original's cards.
void writeLook(const Page& page) {
  const std::vector<ShownCard> cards = shownCards(page.menu);
  const bool ours = !cards.empty() && !cards.front().original;
  const auto card = static_cast<market::CardId>(ours ? cards.front().card : 0);
  const auto set = ours ? page.rules.setOf(card) : std::nullopt;
  if (!set) {
    page.text("look.set", {});
    return;
  }
  const market::CardSet& from = page.rules.sets.at(*set);
  page.text("look.set", from.id);
  page.number("look.points", page.shop.counter().exchangePrice(card).value_or(0));
  page.number("look.place", market::placeIn(from, card));
  page.number("look.total", market::setProgress(from, {}).total);
}

void writeOpening(const Page& page) {
  const CardPackOpening& opening = page.menu.opening();
  page.text("open.stage", nameOf(StageNames, opening.show().stage));
  page.number("open.tear", std::round(opening.show().tear * Percent));
  page.number("open.light", static_cast<double>(packLight(opening.cards())));
  page.number("open.pack", static_cast<double>(opening.show().pack + 1));
  page.number("open.packs", static_cast<double>(page.menu.page().purchase->packs.size()));
}

void writeResult(const Page& page) {
  const session::PackPurchase& purchase = *page.menu.page().purchase;
  const bool original = page.rules.packs.at(purchase.pack).original;
  std::int32_t cards = 0;
  std::int32_t fresh = 0;
  std::int32_t spares = 0;
  std::int32_t bits = 0;
  std::int32_t points = 0;
  const auto count = [&](const session::MarketCard& card) {
    ++cards;
    fresh += card.isNew ? 1 : 0;
    if (!original && card.copies > page.rules.spares.keep) {
      ++spares;
      bits += page.rules.spares.bits.at(market::indexOf(card.rarity));
      points += page.rules.spares.points.at(market::indexOf(card.rarity));
    }
  };
  for (const auto& opened : purchase.packs) {
    for (const session::MarketCard& card : opened) {
      count(card);
    }
  }
  if (purchase.boxCard) {
    count(*purchase.boxCard);
  }
  page.number("result.packs", static_cast<double>(purchase.packs.size()));
  page.flag("result.box", purchase.boxCard.has_value());
  page.number("result.cards", cards);
  page.number("result.new", fresh);
  page.number("result.before", purchase.before.owned);
  page.number("result.after", purchase.after.owned);
  page.number("result.total", purchase.after.total);
  page.number("result.spares", spares);
  page.number("result.spare_bits", bits);
  page.number("result.spare_points", points);
  page.text("result.step", page.menu.page().step);
}

void writeSpares(const Page& page) {
  const CardSpares& spares = page.menu.spares();
  const SpareSum sum = spares.sum(page.shop);
  page.number("sell.marked", sum.marked);
  page.number("sell.bits", sum.sum);
  page.number("sell.points", sum.points);
  page.text("sell.focus", nameOf(FocusNames, spares.focused()));
  page.number("sell.top", static_cast<double>(spares.top()));
  page.number("sell.total", static_cast<double>(spares.rows().size()));
  for (std::size_t rarity = 0; rarity < market::Rarities; ++rarity) {
    page.number(std::format("sell.rarity.{}.count", rarity), sum.counts.at(rarity));
    page.number(std::format("sell.rarity.{}.bits", rarity), sum.bits.at(rarity));
  }
}

// Of the set on screen: the album's, or the chosen pack's.
void writeRarities(const Page& page) {
  const bool album = page.menu.page().listed() == MarketView::Album;
  const std::optional<std::size_t> set =
      album ? std::optional{page.menu.page().album.set} : page.packSet();
  for (std::size_t rarity = 0; rarity < market::Rarities; ++rarity) {
    const market::Progress progress =
        set ? market::rarityProgress(page.rules.sets.at(*set), static_cast<market::Rarity>(rarity),
                                     page.shop.collection().owned())
            : market::Progress{};
    page.number(std::format("rarity.{}.owned", rarity), progress.owned);
    page.number(std::format("rarity.{}.total", rarity), progress.total);
  }
}

void writeSteps(const Page& page) {
  std::size_t counted = 0;
  for (const market::AlbumStep& step : page.rules.album) {
    if (step.set) {
      page.text(std::format("album.set.{}.back", *step.set), step.prize.back);
      continue;
    }
    const std::string prefix = std::format("album.step.{}.", counted++);
    page.text(prefix + "id", step.id);
    page.number(prefix + "cards", step.cards);
    page.flag(prefix + "done", page.shop.collection().state().steps.contains(step.id));
  }
  page.number("album.step.count", static_cast<double>(counted));
}

void writeAlbum(const Page& page) {
  writeRarities(page);
  const market::Progress whole = market::albumProgress(page.rules, page.shop.collection().owned());
  page.number("album.set", static_cast<double>(page.menu.page().album.set));
  page.flag("album.missing", page.menu.page().album.missing);
  page.number("album.owned", whole.owned);
  page.number("album.total", whole.total);
  page.number("album.steps_done", static_cast<double>(page.shop.collection().state().steps.size()));
  page.number("album.steps", static_cast<double>(page.rules.album.size()));
  page.number("album.choices",
              static_cast<double>(page.shop.collection().state().shinyChoices.size()));
  page.number("album.set.count", static_cast<double>(page.rules.sets.size()));
  for (std::size_t set = 0; set < page.rules.sets.size(); ++set) {
    const market::Progress progress =
        market::setProgress(page.rules.sets[set], page.shop.collection().owned());
    page.text(std::format("album.set.{}.id", set), page.rules.sets[set].id);
    page.number(std::format("album.set.{}.owned", set), progress.owned);
    page.number(std::format("album.set.{}.total", set), progress.total);
  }
  writeSteps(page);
}

} // namespace

ScreenSettings cardMarketSettings(const CardMarketMenu& menu, const CardMarketSources& sources) {
  ScreenSettings out;
  if (menu.page().view == MarketView::Closed) {
    addTextSetting(out, "card_market.view", nameOf(ViewNames, menu.page().view));
    return out;
  }
  const Page page{.out = out, .menu = menu, .sources = sources};
  writeShop(page);
  writeShelf(page);
  writeRack(page);
  writePack(page);
  writeCards(page);
  if (menu.page().view == MarketView::Card) {
    writeLook(page);
  }
  if (menu.page().purchase) {
    writeResult(page);
    writeOpening(page);
  }
  writeSpares(page);
  writeAlbum(page);
  return out;
}

} // namespace dwe::app
