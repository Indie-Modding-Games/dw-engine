#pragma once

#include <CardMarketAlbum.hpp>
#include <CardMarketPacks.hpp>
#include <CardMarketRecord.hpp>
#include <CardMarketRules.hpp>
#include <SectionRules.hpp>

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::session {

class CardDecks;
class CardDuelAdapter;
class CardsAdapter;
class InventoryAdapter;

enum class PackAmount : std::uint8_t { One, Five, Box };
inline constexpr std::size_t PackAmounts = 3;
inline constexpr std::int32_t FivePacks = 5;

enum class SpareTrade : std::uint8_t { Bits, Points };

// A rarity of the original's cards, five of them counted down from the rarest, among the packs'
// four; the last two are common.
[[nodiscard]] game::card_market::Rarity packRarity(std::int32_t original);

// A card out of a pack. The original pack's are cards of data/cards, with their rarity brought to
// the four of the packs.
struct MarketCard {
  std::int32_t card = 0;
  game::card_market::Rarity rarity = game::card_market::Rarity::C;
  bool shiny = false;
  bool featured = false;
  // The copies held with this one.
  std::int32_t copies = 0;
  // The player never had it before.
  bool isNew = false;

  bool operator==(const MarketCard&) const = default;
};

// What an order opened, pack by pack in the order the cards come out.
struct PackPurchase {
  std::size_t pack = 0;
  std::vector<std::vector<MarketCard>> packs;
  // The one a box adds.
  std::optional<MarketCard> boxCard;
  // The pack's set, or the original's cards, before and after.
  game::card_market::Progress before;
  game::card_market::Progress after;
  // The steps of the collection it reached.
  std::vector<std::size_t> steps;
};

struct CardMarketDesc {
  // They must outlive the market.
  CardDuelAdapter* duels = nullptr;
  CardsAdapter* cards = nullptr;
  InventoryAdapter* inventory = nullptr;
  // Without them no card counts as in a deck but those of the duels' own.
  CardDecks* decks = nullptr;
};

class CardMarket;

// The packs each shop has left: the ones bought are gone, and every day brings some more.
class MarketShelves {
public:
  explicit MarketShelves(CardMarket* market) : market_{market} {}

  // How many the open shop has; nothing when the shops never run out.
  [[nodiscard]] std::optional<std::int32_t> left() const;
  // The days until it is full again.
  [[nodiscard]] std::int32_t fullIn() const;
  void startNewDays(std::int32_t days);

private:
  friend class MarketCounter;

  void take(std::int32_t packs);

  CardMarket* market_;
};

// The counter: what an order costs, the packs it opens and the spare copies it takes back.
class MarketCounter {
public:
  explicit MarketCounter(CardMarket* market) : market_{market} {}

  // What an amount of a pack costs in the open shop, or nothing when it is not for sale that way.
  [[nodiscard]] std::optional<std::int32_t> price(const game::card_market::ShopPack& offer,
                                                  PackAmount amount) const;
  // How many packs an amount is.
  [[nodiscard]] static std::int32_t packs(const game::card_market::ShopPack& offer,
                                          PackAmount amount);
  // Whether the open shop has that many left.
  [[nodiscard]] bool inStock(const game::card_market::ShopPack& offer, PackAmount amount) const;
  [[nodiscard]] std::int32_t money() const;
  // Pays and opens an order; nothing when it cannot be bought.
  std::optional<PackPurchase> buy(const game::card_market::ShopPack& offer, PackAmount amount);
  // The odds of a card of the original's pack, in percent.
  [[nodiscard]] game::card_market::PerRarity originalOdds() const;
  // The packs won of a kind, and opening one of them.
  [[nodiscard]] std::int32_t freePacks(std::size_t pack) const;
  std::optional<PackPurchase> openFree(std::size_t pack);
  // What some spare copies are worth, by card, and handing them in; only spares are taken.
  [[nodiscard]] std::int32_t worth(const std::map<game::card_market::CardId, std::int32_t>& copies,
                                   SpareTrade trade) const;
  bool trade(const std::map<game::card_market::CardId, std::int32_t>& copies, SpareTrade trade);
  // The points a card costs in the open shop; nothing where it cannot be chosen.
  [[nodiscard]] std::optional<std::int32_t> exchangePrice(game::card_market::CardId card) const;
  // Pays for a copy of it and gives the steps it reached; nothing when it cannot be paid.
  std::optional<std::vector<std::size_t>> exchange(game::card_market::CardId card);

private:
  PackPurchase open(std::size_t pack, std::int32_t packs, bool box);
  std::vector<MarketCard> openOriginal(const game::card_market::PackDef& pack);
  std::vector<MarketCard> openPack(const game::card_market::PackDef& pack);
  MarketCard keep(const game::card_market::PackedCard& card);

  CardMarket* market_;
};

// The player's side: the cards held, what the save keeps of the packs and the collection's steps.
class MarketCollection {
public:
  explicit MarketCollection(CardMarket* market) : market_{market} {}

  // The player's duel cards, and the original's.
  [[nodiscard]] const game::card_market::OwnedCards& owned() const;
  [[nodiscard]] game::card_market::Progress originalProgress() const;
  [[nodiscard]] const CardMarketState& state() const { return record_.state(); }
  // The counters of a set; those of a set never opened are zero.
  [[nodiscard]] SetRecord setRecord(std::size_t set) const;
  // The duels won at the hardest level since the last pack they gave.
  [[nodiscard]] std::int32_t duelWins(const game::card_market::PackDef& pack) const;
  // Gives the packs the duels won have earned.
  void giveDuelPacks();
  // Gives the steps the player has reached and not had yet.
  std::vector<std::size_t> giveSteps();
  // Takes one of the shiny cards the steps gave to choose; false for a card none of them allows.
  bool chooseShiny(game::card_market::CardId card);

private:
  friend class MarketCounter;
  friend class MarketShelves;
  friend class MarketCollectors;
  friend class CardMarket;

  // Takes copies of a card, the plain ones first.
  void remove(game::card_market::CardId card, std::int32_t count);

  CardMarket* market_;
  CardMarketRecord record_;
};

// What a collector of the story can take from the player (routine 268's answer; 0 is the patches'
// own: only the original's talk).
enum class CollectorOffer : std::uint8_t {
  // The player lacks one of the cards, or the shops sell no packs.
  Nothing = 1,
  Ready = 2,
  // The player has them, but one is its last copy or in a deck.
  Needed = 3,
  // The collector took some not long ago.
  Later = 4,
  // The player has all the copies it can hold of the card given for them.
  Full = 5,
};

// The characters of the story who take duel cards (rules: `collectors`).
class MarketCollectors {
public:
  explicit MarketCollectors(CardMarket* market) : market_{market} {}

  [[nodiscard]] CollectorOffer offer(std::int32_t collector) const;
  // Takes the cards and gives the bits or the card for them; false when the offer is not Ready.
  bool trade(std::int32_t collector);
  void startNewDays(std::int32_t days);

private:
  // The copies past the last one and past those the deck with the most of them has.
  [[nodiscard]] std::int32_t spare(game::card_market::CardId card) const;

  CardMarket* market_;
};

// The shop of duel cards by packs (rules/<id>/card_market.yaml), for a player with the card pack:
// the shop the story opened, the counter and the collection's steps. Off, or without the card
// pack, the card shop stays the original.
class CardMarket final : public SectionSystem<game::card_market::CardMarketRules> {
public:
  explicit CardMarket(CardMarketDesc desc);

  core::Result<void> addSaveSections(game::save::SaveSections& sections) override;
  core::Result<void> startNewGame(GameSession& session) override;
  void tick(GameSession& session, const ruleset::ClockAdvance& advance) override;
  void afterLoad(GameSession& session) override;

  // The card_shop option; the save keeps what was earned while it is off.
  void setEnabled(bool on) { enabled_ = on; }
  // Whether the shops sell packs: the option, the rules and the card pack.
  [[nodiscard]] bool active() const;
  [[nodiscard]] const game::card_market::CardMarketRules& rules() const;
  // How many cards of the original's pack are ones the player never had; 0 while the shops sell
  // none.
  [[nodiscard]] std::int32_t alwaysNewOriginals() const;
  core::Result<void> readRules(const ruleset::Ruleset& rules) override;

  // Opens a shop by its number or by the map it is in; false when it sells nothing here.
  bool open(std::int32_t shop);
  bool openAt(std::string_view map);
  void close() { shop_ = nullptr; }
  [[nodiscard]] const game::card_market::ShopDef* shop() const { return shop_; }

  [[nodiscard]] game::card_market::PackRoller roller() const;

  template <class Self>
  [[nodiscard]] auto& counter(this Self& self) {
    return self.counter_;
  }
  template <class Self>
  [[nodiscard]] auto& collection(this Self& self) {
    return self.collection_;
  }

  template <class Self>
  [[nodiscard]] auto& collectors(this Self& self) {
    return self.collectors_;
  }
  template <class Self>
  [[nodiscard]] auto& shelves(this Self& self) {
    return self.shelves_;
  }

private:
  friend class MarketCounter;
  friend class MarketShelves;
  friend class MarketCollection;
  friend class MarketCollectors;

  CardMarketDesc desc_;
  const game::card_market::ShopDef* shop_ = nullptr;
  GameSession* session_ = nullptr;
  bool enabled_ = true;
  MarketShelves shelves_{this};
  MarketCounter counter_{this};
  MarketCollection collection_{this};
  MarketCollectors collectors_{this};
};

} // namespace dwe::session
