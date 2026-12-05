#include <BracketAnimation.hpp>

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace dwe::game::tournament {

BracketAnimation::BracketAnimation(BracketLayout layout, const Bracket& bracket)
    : board_{.layout = std::move(layout),
             .species = bracket.entrants,
             .player = bracket.playerSlot,
             .round1 = bracket.firstRound,
             .round2 = bracket.secondRound,
             .slots = {},
             .shots = {},
             .flashes = {},
             .flashShown = {},
             .match = 1,
             .result = 0,
             .fade = 0,
             .finished = false,
             .sounds = {}} {
  bracket::placeSlots(board_);
}

void BracketAnimation::startIntro() {
  intro_.start(board_.fade);
}

void BracketAnimation::show(BracketShow /*show*/) {
  // STD_addBracket: the slots go on from where they were; the champion's climb is their state 7.
  intro_.stop();
  board_.finished = false;
  board_.fade = 0;
}

void BracketAnimation::tick() {
  if (intro_.active()) {
    intro_.tick(board_.fade);
    return;
  }
  bracket::tickBoard(board_);
}

BracketAnimation::View BracketAnimation::view() const {
  View view;
  const bool board = !intro_.active();
  for (std::size_t slot = 0; slot < Entrants; ++slot) {
    const bracket::Slot& state = board_.slots.at(slot);
    view.slots.at(slot) = {.species = board_.species.at(slot),
                           .x = state.x,
                           .y = state.y,
                           .face = state.face,
                           .flipped = state.flipped};
    const bracket::Shot& shot = board_.shots.at(slot);
    if (shot.active && board) {
      view.shots.push_back({.species = board_.species.at(slot),
                            .x = shot.x,
                            .y = shot.y,
                            .flipped = state.flipped,
                            .doubled = shot.doubled});
    }
    if (board_.flashShown.at(slot) && board) {
      view.flashes.push_back(slot);
    }
  }
  view.fade = board_.fade;
  view.card = intro_.card();
  view.shade = intro_.shade();
  view.intro = intro_.active();
  return view;
}

std::vector<std::int32_t> BracketAnimation::takeSounds() {
  return std::exchange(board_.sounds, {});
}

} // namespace dwe::game::tournament
