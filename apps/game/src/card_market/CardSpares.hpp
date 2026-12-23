#pragma once

#include <CardMarket.hpp>
#include <CardMarketRules.hpp>
#include <CardShop.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

namespace dwe::app {

// The copies of a card past the ones a deck uses, or of one of the original's cards, which the
// original's shop always bought.
struct SpareRow {
  std::int32_t card = 0;
  bool original = false;
  game::card_market::Rarity rarity = game::card_market::Rarity::C;
  std::int32_t copies = 0;
  // How many can go, and what they are worth in bits.
  std::int32_t count = 0;
  std::int32_t bits = 0;
  bool marked = false;
};

struct SpareSum {
  std::array<std::int32_t, game::card_market::Rarities> counts{};
  std::array<std::int32_t, game::card_market::Rarities> bits{};
  std::int32_t marked = 0;
  std::int32_t sum = 0;
  // The original's cards give none.
  std::int32_t points = 0;
};

enum class SpareFocus : std::uint8_t { Cards, Bits, Points };

// The counter's sell tab: the spare copies, the ones marked and what they give.
class CardSpares {
public:
  static constexpr std::size_t Columns = 6;
  static constexpr std::size_t Shown = 12;

  void gather(const session::CardMarket& market, const session::CardShop* originals);
  // Moves over the cards, and past their right end to the two ways of handing them in.
  void move(int columns, int rows);
  void place(std::size_t shown);
  void mark();
  void markAll();
  void focus(SpareFocus focus) { focus_ = focus; }
  // Hands the marked copies in; false when none is marked, or none gives points.
  bool trade(session::CardMarket& market, session::CardShop* originals,
             session::SpareTrade trade) const;

  [[nodiscard]] const std::vector<SpareRow>& rows() const { return rows_; }
  [[nodiscard]] std::size_t cursor() const { return cursor_; }
  // The first row shown.
  [[nodiscard]] std::size_t top() const { return top_; }
  [[nodiscard]] SpareFocus focused() const { return focus_; }
  [[nodiscard]] SpareSum sum(const session::CardMarket& market) const;

private:
  [[nodiscard]] std::map<game::card_market::CardId, std::int32_t> markedDuelCards() const;
  void follow();

  std::vector<SpareRow> rows_;
  std::size_t cursor_ = 0;
  std::size_t top_ = 0;
  SpareFocus focus_ = SpareFocus::Cards;
};

} // namespace dwe::app
