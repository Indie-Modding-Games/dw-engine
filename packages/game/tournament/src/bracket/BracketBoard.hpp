#pragma once

#include <BracketLayout.hpp>
#include <Tournament.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace dwe::game::tournament::bracket {

inline constexpr std::size_t Steps = 8;

// STD_updateBracket's frame counts and numbers.
inline constexpr std::int32_t BlinkFrames = 10;      // the idle frames swap every 10
inline constexpr std::int32_t WaitFrames = 41;       // a pair waits before it climbs and shoots
inline constexpr std::int32_t ClimbSoundFrame = 5;   // playSound(8, 5) as it climbs
inline constexpr std::int32_t ShootPauseFrames = 21; // the shooting frame shows this long
inline constexpr std::int32_t HitFrames = 31;        // the hit's reaction
inline constexpr std::int32_t TurnFrame = 20;        // the winner turns back here
inline constexpr std::int32_t HopSoundFrame = 20;    // playSound(8, 4) as the loser lands
inline constexpr std::int32_t ChampionFrames = 61;   // STD_addBracket(2): the champion at the top
inline constexpr std::int32_t FadeStep = 3;
inline constexpr std::int32_t FullFade = 0x80;
inline constexpr std::int32_t FaceShoot = 2;
inline constexpr std::int32_t FaceBeaten = 3;
// Matches 1 to 4 are the first round, 5 and 6 the second and 7 the final.
inline constexpr std::int32_t SecondRoundMatch = 5;
inline constexpr std::int32_t FinalMatch = 7;
inline constexpr std::size_t ChampionStep = 7;
inline constexpr std::size_t RunnerUpStep = 4;
// The sounds of bank 8.
inline constexpr std::int32_t ClimbSound = 5;
inline constexpr std::int32_t ShootSound = 1;
inline constexpr std::int32_t KnockSound = 3;
inline constexpr std::int32_t LandSound = 4;

struct Slot {
  std::int32_t x = 0;
  std::int32_t y = 0;
  std::size_t step = 0;
  std::int32_t face = 0;
  bool flipped = false;
  std::int32_t state = 0;
  std::int32_t timer = 0;
  std::int32_t counter = 0;
  bool hit = false;
  bool loser = false;
};

struct Shot {
  bool active = false;
  std::int32_t x = 0;
  std::int32_t y = 0;
  std::size_t target = 0;
  bool doubled = false;
};

// The board's state as STD_updateBracket steps it: the fighters' slots and shots, the rounds
// fought so far, the fade and the sounds played.
struct BracketBoard {
  BracketLayout layout;
  std::array<std::int32_t, Entrants> species{};
  std::size_t player = 0;
  std::array<std::size_t, Entrants / 2> round1{};
  std::array<std::size_t, 2> round2{};
  std::array<Slot, Entrants> slots{};
  std::array<Shot, Entrants> shots{};
  std::array<bool, Entrants> flashes{};
  std::array<bool, Entrants> flashShown{};
  std::int32_t match = 1;
  // STD_MATCH_RESULT: 1 won, -1 lost.
  std::int32_t result = 0;
  std::int32_t fade = 0;
  bool finished = false;
  std::vector<std::int32_t> sounds;
};

[[nodiscard]] std::int32_t rowY(const BracketBoard& board, std::size_t step);
// STD_initializeBracket: each slot at the foot of its path, facing as its path says.
void placeSlots(BracketBoard& board);
// The shots' and hit flashes' ticks, then STD_updateBracket.
void tickBoard(BracketBoard& board);
// One slot's frame of STD_updateBracket, by its state.
void stepSlot(BracketBoard& board, std::size_t index, std::array<std::size_t, 2> fighters,
              bool partnerMatch);
// STD_addBracketProjectile: the winner's shot marks its target as the loser.
void shoot(BracketBoard& board, std::size_t slot, std::size_t target, bool winner);
void blink(Slot& slot);

} // namespace dwe::game::tournament::bracket
