#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <GameSession.hpp>
#include <PoopAdapter.hpp>
#include <PoopCareCleanup.hpp>
#include <PoopCareGifts.hpp>
#include <PoopCareRewards.hpp>
#include <PoopCareSave.hpp>

#include <algorithm>
#include <string>

namespace dwe::session {

namespace {

using game::carer::OwnPile;
using game::partner::Tile;

constexpr std::string_view Scooped = "poop care: scooped {} ({}, {}): {:+} points, bag {}/{}";
constexpr std::string_view Thrown = "poop care: emptied {} piles into bin {}: {:+} points";
constexpr std::string_view DayEnded = "poop care: day ended with {} piles left: {:+} points";

std::int64_t sessionNow(const GameSession& session) {
  const ruleset::GameTime time = session.clock().time();
  return game::carer::minuteOf(time.year, time.day, time.hour, time.minute,
                               session.clock().rules().daysPerYear);
}

bool onGround(const PoopAdapter& poop, std::string_view map, Tile tile) {
  const auto piles = poop.store().onMap(map);
  return std::ranges::any_of(piles, [&](const auto& pile) { return pile.tile == tile; });
}

} // namespace

std::int32_t PoopCareCleanup::capacity() const {
  return setup_->rules ? game::carer::bagCapacity(*setup_->rules, save_->record()) : 0;
}

void PoopCareCleanup::noteDropped(GameSession& session, std::string_view map, Tile tile) {
  if (!setup_->active()) {
    return;
  }
  game::carer::noteDropped(
      save_->record(),
      {.map = std::string{map}, .x = tile.x, .y = tile.y, .dropped = sessionNow(session)});
}

bool PoopCareCleanup::scoopable(std::string_view map, Tile tile) const {
  if (!setup_->active() || setup_->desc.poop == nullptr) {
    return false;
  }
  return onGround(*setup_->desc.poop, map, tile);
}

ScoopResult PoopCareCleanup::scoop(GameSession& session, std::string_view map, Tile tile,
                                   bool takeFromGround) {
  if (!setup_->active()) {
    return ScoopResult::Off;
  }
  if (!gifts_->hasKit()) {
    return ScoopResult::NoKit;
  }
  game::carer::CarerRecord& record = save_->record();
  if (record.bag >= capacity()) {
    return ScoopResult::BagFull;
  }
  PoopAdapter* poop = setup_->desc.poop;
  if (takeFromGround && (poop == nullptr || !poop->store().remove(map, tile))) {
    return ScoopResult::NoPile;
  }
  const bool own = !coop_ || std::ranges::any_of(record.piles, [&](const OwnPile& pile) {
    return pile.map == map && pile.x == tile.x && pile.y == tile.y;
  });
  const game::carer::Outcome outcome =
      game::carer::scoop(record, *setup_->rules, map, tile.x, tile.y, sessionNow(session), own);
  core::logInfo("{}", core::formatMessage(Scooped, map, tile.x, tile.y, outcome.points, record.bag,
                                          capacity()));
  rewards_->apply(session, outcome);
  return ScoopResult::Scooped;
}

ThrowResult PoopCareCleanup::throwAway(GameSession& session, std::string_view bin) {
  if (!setup_->active()) {
    return ThrowResult::Off;
  }
  const game::carer::Outcome outcome =
      game::carer::throwAway(save_->record(), *setup_->rules, bin, cityBins_);
  if (outcome.emptied == 0) {
    return ThrowResult::Empty;
  }
  core::logInfo("{}", core::formatMessage(Thrown, outcome.emptied, bin, outcome.points));
  rewards_->apply(session, outcome);
  return ThrowResult::Thrown;
}

void PoopCareCleanup::meetResident(GameSession& session, std::int32_t species) {
  if (!setup_->active()) {
    return;
  }
  const std::int64_t day = sessionNow(session) / (24 * 60);
  const auto praise = game::carer::meetResident(save_->record(), *setup_->rules, species, day);
  if (praise) {
    rewards_->praise(species, *praise);
  }
}

void PoopCareCleanup::endDay(GameSession& session) {
  game::carer::CarerRecord& record = save_->record();
  if (const PoopAdapter* poop = setup_->desc.poop; poop != nullptr) {
    game::carer::forgetGone(record, [&](const OwnPile& pile) {
      return onGround(*poop, pile.map, Tile{.x = pile.x, .y = pile.y});
    });
  }
  const auto left = static_cast<std::int32_t>(record.piles.size());
  const game::carer::Outcome outcome = game::carer::endDay(record, *setup_->rules, left);
  core::logInfo("{}", core::formatMessage(DayEnded, left, outcome.points));
  rewards_->apply(session, outcome);
}

} // namespace dwe::session
