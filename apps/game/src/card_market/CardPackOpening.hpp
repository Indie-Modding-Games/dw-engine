#pragma once

#include <CardMarket.hpp>

#include <cstddef>
#include <cstdint>
#include <vector>

namespace dwe::app {

enum class PackStage : std::uint8_t { Sealed, Torn, Backs, Shown, Done };

// The light of a pack before it opens, which never promises more than there is.
enum class PackLight : std::uint8_t { TwoRares, MoreRares, S, Ss };
[[nodiscard]] PackLight packLight(const std::vector<session::MarketCard>& cards);

// Where the show of an order's packs is.
struct PackShow {
  PackStage stage = PackStage::Done;
  // How far the pack is torn, from 0 to 1.
  double tear = 0;
  std::size_t pack = 0;
  std::size_t cursor = 0;
  std::vector<bool> turned;
  // Seconds in the stage, or since the last card a held button turned.
  double waited = 0;
  bool tearing = false;
};

// The show of an order's packs, one after another: the sealed pack is torn, its light tells the
// best card, the cards come face down and are turned, and an SS has the screen for itself. Holding
// the button goes through all of it. The cards are already the player's: skipping loses nothing.
class CardPackOpening {
public:
  void start(const session::PackPurchase& purchase);

  // Once per engine tick, with whether the confirm button is down.
  void tick(double seconds, bool down);
  // Tears the pack, turns the chosen card or goes on.
  void confirm();
  void turnAll();
  void skip() { show_.stage = PackStage::Done; }
  void move(int step);

  [[nodiscard]] const PackShow& show() const { return show_; }
  [[nodiscard]] bool done() const { return show_.stage == PackStage::Done; }
  [[nodiscard]] const std::vector<session::MarketCard>& cards() const {
    return packs_.at(show_.pack);
  }

private:
  void begin(std::size_t pack);
  void enter(PackStage stage);
  void turn(std::size_t card);
  // The next card face down, in the order they came.
  void pointToNext();
  void goOn();

  // The box's own card is a last pack that comes already open.
  std::vector<std::vector<session::MarketCard>> packs_;
  std::size_t sealedPacks_ = 0;
  PackShow show_;
  // The button that bought the packs does not open them: it must come up first.
  bool released_ = false;
  // Seconds the button has been down: a press alone, however late, is not a hold.
  double held_ = 0;
};

} // namespace dwe::app
