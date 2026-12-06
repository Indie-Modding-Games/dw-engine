#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>

#include "bracket/BracketBoard.hpp"

namespace dwe::game::tournament::bracket {

namespace {

// A slot's frame with what it knows of the board.
struct SlotFrame {
  BracketBoard& board;
  Slot& slot;
  std::size_t index;
  const BracketLayout::Path& path;

  [[nodiscard]] std::int32_t pathX(std::size_t step) const {
    return step < Steps ? path.x.at(step) : 0;
  }
  [[nodiscard]] bool pathFlip(std::size_t step) const { return step < Steps && path.flip.at(step); }
  [[nodiscard]] bool atStep() const {
    return slot.y == rowY(board, slot.step) && slot.x == pathX(slot.step);
  }
};

void waitFrame(const SlotFrame& frame) {
  Slot& slot = frame.slot;
  ++slot.timer;
  ++slot.counter;
  blink(slot);
  if (slot.counter >= WaitFrames) {
    slot.counter = 0;
    ++slot.state;
  }
}

void climbFrame(const SlotFrame& frame) {
  Slot& slot = frame.slot;
  ++slot.timer;
  ++slot.counter;
  if (slot.counter == ClimbSoundFrame) {
    frame.board.sounds.push_back(ClimbSound);
  }
  if (slot.y != rowY(frame.board, slot.step)) {
    --slot.y;
  }
  blink(slot);
  if (frame.atStep()) {
    slot.counter = 0;
    ++slot.state;
  }
}

// Whether the slot wins the match the bracket drew for it.
bool wins(const BracketBoard& board, std::size_t index) {
  if (board.match < SecondRoundMatch) {
    return index == board.round1.at(static_cast<std::size_t>(board.match - 1));
  }
  return board.match < FinalMatch &&
         index == board.round2.at(static_cast<std::size_t>(board.match - SecondRoundMatch));
}

void faceOffFrame(const SlotFrame& frame, std::array<std::size_t, 2> fighters, bool partnerMatch) {
  Slot& slot = frame.slot;
  ++slot.timer;
  ++slot.counter;
  blink(slot);
  if (partnerMatch) {
    frame.board.fade = std::min(frame.board.fade + FadeStep, FullFade);
    return;
  }
  if (slot.counter < WaitFrames) {
    return;
  }
  slot.face = FaceShoot;
  frame.board.sounds.push_back(ShootSound);
  slot.timer = 0;
  slot.counter = 0;
  slot.hit = false;
  const std::size_t index = frame.index;
  shoot(frame.board, index, index == fighters[0] ? fighters[1] : fighters[0],
        wins(frame.board, index));
  ++slot.state;
}

void shotFrame(const SlotFrame& frame) {
  Slot& slot = frame.slot;
  if (slot.face == FaceShoot) {
    ++slot.counter;
  } else {
    ++slot.timer;
    blink(slot);
  }
  if (slot.counter >= ShootPauseFrames) {
    slot.face = 0;
    slot.timer = 0;
    slot.counter = 0;
  }
  if (!slot.hit) {
    return;
  }
  slot.counter = 0;
  slot.timer = 0;
  ++slot.state;
  if (slot.loser) {
    // STD_addBracketHitFlash.
    frame.board.flashes.at(frame.index) = true;
  } else {
    slot.flipped = !slot.flipped;
  }
}

void hitFrame(const SlotFrame& frame) {
  Slot& slot = frame.slot;
  ++slot.timer;
  if (slot.loser) {
    slot.face = FaceBeaten;
    if (slot.timer >= HitFrames) {
      slot.timer = 0;
      ++slot.state;
      frame.board.sounds.push_back(KnockSound);
    }
    return;
  }
  if (slot.timer == TurnFrame) {
    slot.flipped = !slot.flipped;
  }
  if (slot.timer >= HitFrames) {
    ++slot.step;
    slot.state += 2;
    if (slot.face == FaceShoot) {
      slot.face = 0;
    }
  }
}

void hopFrame(const SlotFrame& frame) {
  Slot& slot = frame.slot;
  const std::vector<std::int32_t>& hopY = frame.board.layout.hopY;
  if (!std::cmp_less(slot.timer, hopY.size())) {
    ++slot.state;
    return;
  }
  slot.y = rowY(frame.board, slot.step) + hopY.at(static_cast<std::size_t>(slot.timer++));
  if (slot.timer == HopSoundFrame) {
    frame.board.sounds.push_back(LandSound);
  }
}

// The partner won: it steps up past the loser's place and the next match comes up.
void partnerAdvances(const SlotFrame& frame) {
  BracketBoard& board = frame.board;
  Slot& slot = frame.slot;
  slot.x = frame.pathX(slot.step + 1);
  slot.face = 0;
  slot.flipped = frame.pathFlip(slot.step + 1);
  slot.step += 2;
  slot.counter = 0;
  slot.timer = 0;
  slot.state = 0;
  if (board.match < SecondRoundMatch) {
    board.round1.at(board.player / 2) = board.player;
  }
  if (board.match < FinalMatch) {
    board.round2.at(board.player / 4) = board.player;
  }
  ++board.match;
}

// After the partner's match: the winner where it stands, the loser beaten a step down.
void partnerMatchOver(const SlotFrame& frame) {
  Slot& slot = frame.slot;
  const bool isPlayer = frame.index == frame.board.player;
  if (frame.board.result == 1 && isPlayer) {
    partnerAdvances(frame);
  } else if (frame.board.result == 1 || isPlayer) {
    slot.y = rowY(frame.board, slot.step - 1);
    slot.face = FaceBeaten;
  } else {
    slot.x = frame.pathX(slot.step - 1);
    slot.face = 0;
  }
}

// The winner of a match the partner does not play walks to its next step once the loser landed.
void winnerWalksOn(const SlotFrame& frame) {
  Slot& slot = frame.slot;
  ++slot.timer;
  blink(slot);
  if (frame.board.slots.at(frame.board.shots.at(frame.index).target).state != 6) {
    return;
  }
  const std::int32_t x = frame.pathX(slot.step);
  if (slot.x > x) {
    --slot.x;
  }
  if (slot.x < x) {
    ++slot.x;
  }
  if (frame.atStep()) {
    slot.flipped = frame.pathFlip(slot.step);
    ++slot.step;
    slot.counter = 0;
    slot.timer = 0;
    slot.face = 0;
    slot.state = 0;
    ++frame.board.match;
  }
}

void championFrame(const SlotFrame& frame) {
  Slot& slot = frame.slot;
  ++slot.timer;
  const bool champion = frame.index == frame.board.player;
  const std::size_t step = champion ? ChampionStep : RunnerUpStep;
  slot.x = frame.pathX(step);
  slot.y = rowY(frame.board, step);
  slot.flipped = frame.pathFlip(step);
  slot.face = champion ? 0 : FaceBeaten;
  if (slot.timer >= ChampionFrames) {
    frame.board.finished = true;
  }
}

} // namespace

void stepSlot(BracketBoard& board, std::size_t index, std::array<std::size_t, 2> fighters,
              bool partnerMatch) {
  const SlotFrame frame{.board = board,
                        .slot = board.slots.at(index),
                        .index = index,
                        .path = board.layout.paths.at(index)};
  switch (frame.slot.state) {
  case 0:
    waitFrame(frame);
    break;
  case 1:
    climbFrame(frame);
    break;
  case 2:
    faceOffFrame(frame, fighters, partnerMatch);
    break;
  case 3:
    shotFrame(frame);
    break;
  case 4:
    hitFrame(frame);
    break;
  case 5:
    hopFrame(frame);
    break;
  case 6:
    if (partnerMatch) {
      partnerMatchOver(frame);
    } else if (!frame.slot.loser) {
      winnerWalksOn(frame);
    }
    break;
  case 7:
    championFrame(frame);
    break;
  default:
    break;
  }
}

} // namespace dwe::game::tournament::bracket
