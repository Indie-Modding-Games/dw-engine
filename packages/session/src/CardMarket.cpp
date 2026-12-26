#include <CardDuelAdapter.hpp>
#include <CardMarket.hpp>
#include <CardsAdapter.hpp>
#include <CoreAssert.hpp>
#include <CoreLog.hpp>
#include <GameSession.hpp>
#include <InventoryAdapter.hpp>

#include <algorithm>
#include <iterator>
#include <set>
#include <utility>

namespace dwe::session {

namespace {

namespace market = game::card_market;
using market::CardId;
using market::Rarity;

Rarity bestOf(const std::vector<MarketCard>& cards) {
  return std::ranges::max(cards, {}, &MarketCard::rarity).rarity;
}

} // namespace

Rarity packRarity(std::int32_t original) {
  constexpr auto Last = static_cast<std::int32_t>(market::Rarities) - 1;
  return static_cast<Rarity>(Last - std::clamp(original, 0, Last));
}

std::optional<std::int32_t> MarketCounter::price(const market::ShopPack& offer,
                                                 PackAmount amount) const {
  if (offer.price <= 0) {
    return std::nullopt;
  }
  switch (amount) {
  case PackAmount::One:
    return offer.price;
  case PackAmount::Five:
    return offer.price * FivePacks;
  case PackAmount::Box:
    return offer.box ? std::optional{offer.box->price} : std::nullopt;
  }
  return std::nullopt;
}

std::int32_t MarketCounter::packs(const market::ShopPack& offer, PackAmount amount) {
  switch (amount) {
  case PackAmount::One:
    return 1;
  case PackAmount::Five:
    return FivePacks;
  case PackAmount::Box:
    return offer.box ? offer.box->packs : 0;
  }
  return 0;
}

bool MarketCounter::inStock(const market::ShopPack& offer, PackAmount amount) const {
  const std::optional<std::int32_t> left = market_->shelves().left();
  return !left || packs(offer, amount) <= *left;
}

std::int32_t MarketCounter::money() const {
  const InventoryAdapter* inventory = market_->desc_.inventory;
  return inventory != nullptr ? inventory->inventory().money() : 0;
}

std::optional<PackPurchase> MarketCounter::buy(const market::ShopPack& offer, PackAmount amount) {
  const std::optional<std::int32_t> cost = price(offer, amount);
  if (!cost || *cost > money() || !inStock(offer, amount) || !market_->active() ||
      market_->session_ == nullptr) {
    return std::nullopt;
  }
  market_->desc_.inventory->inventory().spendMoney(*cost);
  const std::int32_t bought = packs(offer, amount);
  market_->shelves_.take(bought);
  core::logInfo("[card_market] {} packs of '{}' for {} bits", bought,
                market_->rules().packs.at(offer.pack).id, *cost);
  return open(offer.pack, bought, amount == PackAmount::Box);
}

std::optional<std::int32_t> MarketShelves::left() const {
  const auto& shelf = market_->rules().shelf;
  if (!shelf || market_->shop() == nullptr) {
    return std::nullopt;
  }
  const auto& shelves = market_->collection_.state().shelves;
  const auto found = shelves.find(market_->shop()->id);
  return found != shelves.end() ? std::min(found->second, shelf->size) : shelf->size;
}

std::int32_t MarketShelves::fullIn() const {
  const auto& shelf = market_->rules().shelf;
  const std::int32_t missing = shelf ? shelf->size - left().value_or(shelf->size) : 0;
  return missing > 0 ? (missing + shelf->perDay - 1) / shelf->perDay : 0;
}

void MarketShelves::take(std::int32_t packs) {
  if (const std::optional<std::int32_t> now = left()) {
    market_->collection_.record_.state().shelves[market_->shop()->id] = *now - packs;
  }
}

void MarketShelves::startNewDays(std::int32_t days) {
  if (!market_->sectionRules() || !market_->rules().shelf) {
    return;
  }
  const market::PackShelf& shelf = *market_->rules().shelf;
  auto& shelves = market_->collection_.record_.state().shelves;
  for (auto& [shop, left] : shelves) {
    left += days * shelf.perDay;
  }
  std::erase_if(shelves, [&shelf](const auto& row) { return row.second >= shelf.size; });
}

std::int32_t MarketCounter::freePacks(std::size_t pack) const {
  const auto& won = market_->collection_.state().freePacks;
  const auto found = won.find(market_->rules().packs.at(pack).id);
  return found != won.end() ? found->second : 0;
}

std::optional<PackPurchase> MarketCounter::openFree(std::size_t pack) {
  if (!market_->active() || market_->session_ == nullptr || freePacks(pack) <= 0) {
    return std::nullopt;
  }
  auto& won = market_->collection_.record_.state().freePacks;
  const auto found = won.find(market_->rules().packs.at(pack).id);
  if (--found->second == 0) {
    won.erase(found);
  }
  return open(pack, 1, false);
}

PackPurchase MarketCounter::open(std::size_t pack, std::int32_t packs, bool box) {
  const market::PackDef& def = market_->rules().packs.at(pack);
  const auto progress = [this, &def] {
    return def.original ? market_->collection_.originalProgress()
                        : market::packProgress(market_->rules(), def, market_->collection_.owned());
  };
  PackPurchase purchase{
      .pack = pack, .packs = {}, .boxCard = {}, .before = progress(), .after = {}, .steps = {}};
  for (std::int32_t i = 0; i < packs; ++i) {
    purchase.packs.push_back(def.original ? openOriginal(def) : openPack(def));
  }
  if (box && !def.original) {
    purchase.boxCard = keep(market_->roller().boxCard(def, market_->session_->random()));
  }
  purchase.after = progress();
  purchase.steps = market_->collection_.giveSteps();
  return purchase;
}

// The original's draws one after the other, the last `alwaysNew` of them among the cards the
// player never had.
std::vector<MarketCard> MarketCounter::openOriginal(const market::PackDef& pack) {
  std::vector<MarketCard> opened;
  game::inventory::CardCollection* cards = market_->desc_.cards->collection();
  if (cards == nullptr) {
    return opened;
  }
  const std::int32_t draws = cards->rules().pack.draws;
  for (std::int32_t draw = 0; draw < draws; ++draw) {
    ruleset::Random& random = market_->session_->random();
    const auto drawn = draw >= draws - pack.alwaysNew ? cards->drawMissingCard(random)
                                                      : cards->drawPackCard(random);
    if (drawn) {
      const assets::CardEntry* entry = cards->table().find(drawn->card);
      opened.push_back({.card = drawn->card,
                        .rarity = entry != nullptr ? packRarity(entry->rarity) : Rarity::C,
                        .shiny = false,
                        .featured = false,
                        .copies = cards->copies(drawn->card),
                        .isNew = drawn->isNew});
    }
  }
  return opened;
}

std::vector<MarketCard> MarketCounter::openPack(const market::PackDef& pack) {
  const market::CardMarketRules& rules = market_->rules();
  // A pack of one set moves the luck of its set; one of several has none of its own.
  SetRecord spare;
  SetRecord& record =
      pack.sets.size() == 1
          ? market_->collection_.record_.state().sets[rules.sets.at(pack.sets.front()).id]
          : spare;
  std::vector<MarketCard> opened;
  for (const market::PackedCard& card :
       market_->roller().open(pack, record.counters, market_->session_->random())) {
    opened.push_back(keep(card));
  }
  record.last.push_back(bestOf(opened));
  while (std::cmp_greater(record.last.size(), rules.history)) {
    record.last.erase(record.last.begin());
  }
  return opened;
}

MarketCard MarketCounter::keep(const market::PackedCard& card) {
  market_->desc_.duels->record().addCard(card.card);
  if (card.shiny) {
    ++market_->collection_.record_.state().shiny[card.card];
  }
  const std::int32_t copies = market::copiesOf(market_->collection_.owned(), card.card);
  return {.card = card.card,
          .rarity = card.rarity,
          .shiny = card.shiny,
          .featured = card.featured,
          .copies = copies,
          .isNew = copies == 1};
}

std::int32_t MarketCounter::worth(const std::map<CardId, std::int32_t>& copies,
                                  SpareTrade trade) const {
  const market::SpareRules& spares = market_->rules().spares;
  const market::PerRarity& each = trade == SpareTrade::Bits ? spares.bits : spares.points;
  std::int32_t sum = 0;
  for (const auto& [card, count] : copies) {
    if (const auto rarity = market_->rules().rarityOf(card)) {
      sum += count * each.at(market::indexOf(*rarity));
    }
  }
  return sum;
}

bool MarketCounter::trade(const std::map<CardId, std::int32_t>& copies, SpareTrade trade) {
  const std::int32_t keepCopies = market_->rules().spares.keep;
  const bool spare = std::ranges::all_of(copies, [this, keepCopies](const auto& row) {
    return row.second > 0 &&
           market::copiesOf(market_->collection_.owned(), row.first) - row.second >= keepCopies;
  });
  if (copies.empty() || !spare) {
    return false;
  }
  const std::int32_t sum = worth(copies, trade);
  for (const auto& [card, count] : copies) {
    market_->collection_.remove(card, count);
  }
  if (trade == SpareTrade::Bits) {
    market_->desc_.inventory->inventory().addMoney(sum);
  } else {
    market_->collection_.record_.state().points += sum;
  }
  return true;
}

CardMarket::CardMarket(CardMarketDesc desc)
    : SectionSystem{
          {.section = market::CardMarketSectionName, .read = market::parseCardMarketRules}},
      desc_{desc} {}

core::Result<void> CardMarket::addSaveSections(game::save::SaveSections& sections) {
  return sections.add(std::string{CardMarketRecord::SaveName}, collection_.record_,
                      game::save::MigrationChain{});
}

core::Result<void> CardMarket::startNewGame(GameSession& session) {
  session_ = &session;
  collection_.record_.state() = {};
  close();
  return {};
}

void CardMarket::tick(GameSession& session, const ruleset::ClockAdvance& /*advance*/) {
  session_ = &session;
}

void CardMarket::afterLoad(GameSession& session) {
  session_ = &session;
  close();
}

bool CardMarket::active() const {
  return enabled_ && sectionRules().has_value() && desc_.duels != nullptr &&
         desc_.cards != nullptr && desc_.inventory != nullptr && desc_.duels->data() != nullptr;
}

const market::CardMarketRules& CardMarket::rules() const {
  DWE_ASSERT(sectionRules().has_value());
  return *sectionRules();
}

std::int32_t CardMarket::alwaysNewOriginals() const {
  if (!active()) {
    return 0;
  }
  const auto pack = std::ranges::find_if(rules().packs, &market::PackDef::original);
  return pack != rules().packs.end() ? pack->alwaysNew : 0;
}

core::Result<void> CardMarket::readRules(const ruleset::Ruleset& rules) {
  close();
  return SectionSystem::readRules(rules);
}

bool CardMarket::open(std::int32_t shop) {
  shop_ = active() ? rules().shop(shop) : nullptr;
  collection_.giveDuelPacks();
  return shop_ != nullptr;
}

bool CardMarket::openAt(std::string_view map) {
  shop_ = active() ? rules().shopAt(map) : nullptr;
  collection_.giveDuelPacks();
  return shop_ != nullptr;
}

const market::OwnedCards& MarketCollection::owned() const {
  return market_->desc_.duels->record().collection();
}

void MarketCollection::remove(CardId card, std::int32_t count) {
  market_->desc_.duels->record().removeCards(card, static_cast<std::uint8_t>(count));
  auto& shiny = record_.state().shiny;
  if (const auto found = shiny.find(card); found != shiny.end()) {
    found->second = static_cast<std::uint8_t>(
        std::min<std::int32_t>(found->second, market::copiesOf(owned(), card)));
  }
}

market::Progress MarketCollection::originalProgress() const {
  const game::inventory::CardCollection* cards = market_->desc_.cards->collection();
  if (cards == nullptr) {
    return {};
  }
  // The cards of the card book.
  const auto& listed = cards->rules();
  market::Progress progress;
  for (std::int32_t card = listed.firstListed; card <= listed.lastListed; ++card) {
    ++progress.total;
    progress.owned += cards->copies(card) > 0 ? 1 : 0;
  }
  return progress;
}

market::PerRarity MarketCounter::originalOdds() const {
  market::PerRarity odds{};
  const game::inventory::CardCollection* cards = market_->desc_.cards->collection();
  if (cards == nullptr) {
    return odds;
  }
  const auto& pack = cards->rules().pack;
  const auto last = static_cast<std::int32_t>(pack.rarityBelow.size());
  for (std::int32_t original = 0; original <= last; ++original) {
    odds.at(market::indexOf(packRarity(original))) +=
        game::inventory::rarityShare(cards->rules(), original) * 100 / pack.rarityRoll;
  }
  return odds;
}

SetRecord MarketCollection::setRecord(std::size_t set) const {
  const auto found = state().sets.find(market_->rules().sets.at(set).id);
  return found != state().sets.end() ? found->second : SetRecord{};
}

market::PackRoller CardMarket::roller() const {
  std::set<CardId> creatures;
  for (const game::card_duel::CardDef& card : desc_.duels->data()->cards()) {
    if (card.kind == game::card_duel::CardKind::Creature) {
      creatures.insert(card.id);
    }
  }
  return market::PackRoller{&rules(), std::move(creatures)};
}

std::int32_t MarketCollection::duelWins(const market::PackDef& pack) const {
  const auto& given = record_.state().duelPacks;
  const auto packs = given.find(pack.id);
  const auto wins =
      static_cast<std::int32_t>(market_->desc_.duels->record().stats().trainingWins.back());
  return std::max(0, wins - (packs != given.end() ? packs->second : 0) * pack.duelWins);
}

void MarketCollection::giveDuelPacks() {
  if (!market_->active()) {
    return;
  }
  for (const market::PackDef& pack : market_->rules().packs) {
    const std::int32_t won = pack.duelWins > 0 ? duelWins(pack) / pack.duelWins : 0;
    if (won > 0) {
      record_.state().duelPacks[pack.id] += won;
      record_.state().freePacks[pack.id] += won;
      core::logInfo("[card_market] {} packs '{}' for the duels won", won, pack.id);
    }
  }
}

std::vector<std::size_t> MarketCollection::giveSteps() {
  std::vector<std::size_t> given;
  CardMarketState& state = record_.state();
  for (std::size_t number = 0; number < market_->rules().album.size(); ++number) {
    const market::AlbumStep& step = market_->rules().album[number];
    if (state.steps.contains(step.id) ||
        !market::stepProgress(market_->rules(), step, owned()).done()) {
      continue;
    }
    state.steps.insert(step.id);
    given.push_back(number);
    if (const auto pack = market::prizePack(market_->rules(), step, owned())) {
      state.freePacks[market_->rules().packs.at(*pack).id] += step.prize.packs;
    }
    if (step.prize.shiny) {
      state.shinyChoices.push_back(*step.prize.shiny);
    }
    core::logInfo("[card_market] step '{}' of the collection reached", step.id);
  }
  return given;
}

bool MarketCollection::chooseShiny(CardId card) {
  const auto rarity = market_->rules().rarityOf(card);
  auto& choices = record_.state().shinyChoices;
  const auto choice = rarity ? std::ranges::find(choices, *rarity) : choices.end();
  if (choice == choices.end()) {
    return false;
  }
  choices.erase(choice);
  market_->desc_.duels->record().addCard(card);
  ++record_.state().shiny[card];
  giveSteps();
  return true;
}

} // namespace dwe::session
