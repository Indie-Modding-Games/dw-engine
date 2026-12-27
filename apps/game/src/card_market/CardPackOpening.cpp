#include "CardPackOpening.hpp"

#include <CardMarketRules.hpp>

#include <algorithm>

namespace dwe::app {
namespace {

using game::card_market::Rarity;

constexpr double TearSeconds = 0.7;
constexpr double TornSeconds = 0.9;
constexpr double HeldCardSeconds = 0.35;
constexpr double HeldShownSeconds = 1.6;
constexpr std::ptrdiff_t ManyRares = 3;

bool allTurned(const PackShow& show) {
  return !std::ranges::contains(show.turned, false);
}

} // namespace

PackLight packLight(const std::vector<session::MarketCard>& cards) {
  const auto atLeast = [&cards](Rarity rarity) {
    return std::ranges::count_if(
        cards, [rarity](const session::MarketCard& card) { return card.rarity >= rarity; });
  };
  if (atLeast(Rarity::Ss) > 0) {
    return PackLight::Ss;
  }
  if (atLeast(Rarity::S) > 0) {
    return PackLight::S;
  }
  return atLeast(Rarity::R) >= ManyRares ? PackLight::MoreRares : PackLight::TwoRares;
}

void CardPackOpening::start(const session::PackPurchase& purchase) {
  packs_ = purchase.packs;
  sealedPacks_ = packs_.size();
  if (purchase.boxCard) {
    packs_.push_back({*purchase.boxCard});
  }
  released_ = false;
  held_ = 0;
  if (packs_.empty() || packs_.front().empty()) {
    show_.stage = PackStage::Done;
    return;
  }
  begin(0);
}

void CardPackOpening::begin(std::size_t pack) {
  show_ = {.pack = pack, .turned = std::vector<bool>(packs_.at(pack).size(), false)};
  enter(pack < sealedPacks_ ? PackStage::Sealed : PackStage::Backs);
}

void CardPackOpening::enter(PackStage stage) {
  show_.stage = stage;
  show_.waited = 0;
}

void CardPackOpening::tick(double seconds, bool down) {
  released_ = released_ || !down;
  const bool held = down && released_;
  held_ = held ? held_ + seconds : 0;
  show_.waited += seconds;
  switch (show_.stage) {
  case PackStage::Sealed:
    if (held || show_.tearing) {
      show_.tear = std::min(1.0, show_.tear + (seconds / TearSeconds));
    }
    if (show_.tear >= 1.0) {
      enter(PackStage::Torn);
    }
    return;
  case PackStage::Torn:
    if (show_.waited >= TornSeconds) {
      enter(PackStage::Backs);
    }
    return;
  case PackStage::Backs:
    if (std::min(held_, show_.waited) >= HeldCardSeconds) {
      show_.waited = 0;
      confirm();
    }
    return;
  case PackStage::Shown:
    if (std::min(held_, show_.waited) >= HeldShownSeconds) {
      confirm();
    }
    return;
  case PackStage::Done:
    return;
  }
}

void CardPackOpening::confirm() {
  switch (show_.stage) {
  case PackStage::Sealed:
    show_.tearing = true;
    return;
  case PackStage::Torn:
    enter(PackStage::Backs);
    return;
  case PackStage::Backs:
    if (allTurned(show_)) {
      goOn();
    } else {
      turn(show_.cursor);
    }
    return;
  case PackStage::Shown:
    enter(PackStage::Backs);
    pointToNext();
    if (allTurned(show_)) {
      goOn();
    }
    return;
  case PackStage::Done:
    return;
  }
}

void CardPackOpening::turn(std::size_t card) {
  show_.waited = 0;
  if (!show_.turned.at(card)) {
    show_.turned.at(card) = true;
    if (cards().at(card).rarity == Rarity::Ss) {
      show_.stage = PackStage::Shown;
      show_.cursor = card;
      return;
    }
  }
  pointToNext();
}

void CardPackOpening::pointToNext() {
  const auto next = std::ranges::find(show_.turned, false);
  if (next != show_.turned.end()) {
    show_.cursor = static_cast<std::size_t>(next - show_.turned.begin());
  }
}

void CardPackOpening::turnAll() {
  if (show_.stage != PackStage::Backs) {
    return;
  }
  for (std::size_t card = 0; card < show_.turned.size() && show_.stage == PackStage::Backs;
       ++card) {
    turn(card);
  }
}

void CardPackOpening::move(int step) {
  if (show_.stage != PackStage::Backs) {
    return;
  }
  const auto count = static_cast<int>(show_.turned.size());
  show_.cursor = static_cast<std::size_t>((static_cast<int>(show_.cursor) + step + count) % count);
}

void CardPackOpening::goOn() {
  if (show_.pack + 1 < packs_.size()) {
    begin(show_.pack + 1);
  } else {
    show_.stage = PackStage::Done;
  }
}

} // namespace dwe::app
