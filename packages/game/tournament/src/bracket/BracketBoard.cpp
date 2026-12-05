#include "bracket/BracketBoard.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace dwe::game::tournament::bracket {

namespace {

// The shots (STD_addBracketProjectile, STD_tickBracketProjectile, STD_renderBracketProjectile):
// where they start from their shooter, their speed by round and how near they hit.
constexpr std::int32_t ShotRightStart = 16;
constexpr std::int32_t ShotLeftStart = -8;
constexpr std::int32_t ShotLowered = 8;
constexpr std::int32_t ShotFirstRoundSpeed = 1;
constexpr std::int32_t ShotSecondRoundSpeed = 3;
constexpr std::int32_t ShotRightReach = 9;
constexpr std::int32_t ShotLeftReach = 0x11;
// STD_tickBracketHitFlash: the flash shows every fifth frame of the hit until frame 16.
constexpr std::int32_t FlashPeriod = 5;
constexpr std::int32_t FlashFrames = 0x10;

std::array<std::size_t, 2> pair(const BracketBoard& board) {
  const std::int32_t match = board.match;
  if (match < SecondRoundMatch) {
    const auto first = static_cast<std::size_t>((match - 1) * 2);
    return {first, first + 1};
  }
  if (match < FinalMatch) {
    const auto pair = static_cast<std::size_t>((match - SecondRoundMatch) * 2);
    return {board.round1.at(pair), board.round1.at(pair + 1)};
  }
  return {board.round2[0], board.round2[1]};
}

void tickShots(BracketBoard& board) {
  const std::int32_t speed =
      board.match < SecondRoundMatch ? ShotFirstRoundSpeed : ShotSecondRoundSpeed;
  for (std::size_t slot = 0; slot < Entrants; ++slot) {
    Shot& shot = board.shots.at(slot);
    if (!shot.active) {
      continue;
    }
    const bool right = board.slots.at(slot).flipped;
    shot.x += right ? speed : -speed;
    Slot& target = board.slots.at(shot.target);
    if ((right && target.x - shot.x < ShotRightReach) ||
        (!right && shot.x - target.x < ShotLeftReach)) {
      target.hit = true;
      shot.active = false;
    }
  }
}

// STD_tickBracketHitFlash runs before the board's update: it goes at frame 16 of the hit and shows
// on every fifth.
void tickFlashes(BracketBoard& board) {
  for (std::size_t slot = 0; slot < Entrants; ++slot) {
    const std::int32_t timer = board.slots.at(slot).timer;
    if (board.flashes.at(slot) && timer >= FlashFrames) {
      board.flashes.at(slot) = false;
    }
    board.flashShown.at(slot) = board.flashes.at(slot) && timer % FlashPeriod == FlashPeriod - 1;
  }
}

// STD_updateBracket.
void update(BracketBoard& board) {
  const std::array<std::size_t, 2> fighters = pair(board);
  const bool partnerMatch = fighters[0] == board.player || fighters[1] == board.player;
  for (std::size_t slot = 0; slot < Entrants; ++slot) {
    if (slot == fighters[0] || slot == fighters[1]) {
      stepSlot(board, slot, fighters, partnerMatch);
    }
  }
  if (!partnerMatch || board.fade != FullFade || board.slots.at(board.player).state != 2) {
    return;
  }
  const std::int32_t next = board.match != FinalMatch ? 6 : 7;
  for (const std::size_t slot : fighters) {
    board.slots.at(slot).state = next;
    if (board.match == FinalMatch) {
      board.slots.at(slot).timer = 0;
    }
  }
  board.finished = true;
}

} // namespace

std::int32_t rowY(const BracketBoard& board, std::size_t step) {
  return step < board.layout.rowY.size() ? board.layout.rowY[step] : 0;
}

void placeSlots(BracketBoard& board) {
  for (std::size_t slot = 0; slot < Entrants; ++slot) {
    board.slots.at(slot) = Slot{.x = board.layout.paths.at(slot).x[0],
                                .y = rowY(board, 0),
                                .step = 1,
                                .face = 0,
                                .flipped = board.layout.paths.at(slot).flip[0],
                                .state = 0,
                                .timer = 0,
                                .counter = 0,
                                .hit = false,
                                .loser = false};
  }
}

void tickBoard(BracketBoard& board) {
  tickShots(board);
  tickFlashes(board);
  update(board);
}

void blink(Slot& slot) {
  if (slot.timer % BlinkFrames == 0) {
    slot.face = (slot.face + 1) & 1;
  }
}

void shoot(BracketBoard& board, std::size_t slot, std::size_t target, bool winner) {
  const Slot& shooter = board.slots.at(slot);
  Shot& shot = board.shots.at(slot);
  shot = Shot{.active = true, .x = 0, .y = shooter.y, .target = target, .doubled = winner};
  if (shooter.flipped) {
    shot.x = shooter.x + ShotRightStart;
  } else {
    shot.x = shooter.x + ShotLeftStart;
    if (!winner) {
      shot.y = shooter.y + ShotLowered;
    }
  }
  if (winner) {
    board.slots.at(target).loser = true;
  }
}

} // namespace dwe::game::tournament::bracket
