#pragma once

#include <BracketLayout.hpp>
#include <Tournament.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "bracket/BracketBoard.hpp"
#include "bracket/BracketIntro.hpp"

// The bracket a cup shows before each of the partner's matches (std/std_main.c:
// STD_initializeBracket, STD_updateBracket, STD_addBracketProjectile, STD_tickBracketProjectile,
// STD_tickBracketHitFlash, STD_addBracketIntro): the eight fighters' sprites climb the tree, the
// matches the partner does not play are fought with shots (the winner's is double) and the loser
// hops down, until the partner's match comes up and the board fades. Pure state, one tick per
// frame of the original (20 a second); the app draws it. Positions are the original's screen
// pixels from its centre (y down).
namespace dwe::game::tournament {

// What the board plays: before a match (STD_addBracket(1)) or the champion's climb to the top
// after the final (STD_addBracket(2)).
enum class BracketShow : std::uint8_t { Match, Champion };

// What the board shows this frame.
struct BracketSlotView {
  std::int32_t species = 0;
  std::int32_t x = 0;
  std::int32_t y = 0;
  // 0 and 1 the idle frames, 2 shooting, 3 beaten.
  std::int32_t face = 0;
  bool flipped = false;
};
struct BracketShotView {
  std::int32_t species = 0;
  std::int32_t x = 0;
  std::int32_t y = 0;
  bool flipped = false;
  // The winner's shot is two icons, the second 8 pixels lower.
  bool doubled = false;
};
struct BracketView {
  std::array<BracketSlotView, Entrants> slots{};
  std::vector<BracketShotView> shots;
  // The slots whose hit flash shows this frame (16 x 16 over the slot).
  std::vector<std::size_t> flashes;
  // 0 (lit) to 128 (dark): STD_BRACKET_FADE, the board's and sprites' darkening.
  std::int32_t fade = 0;
  // The intro's card and shade brightness (MAIN_D_80135166, MAIN_D_80135165): 128 full.
  std::int32_t card = 0;
  std::int32_t shade = 0;
  bool intro = false;
};

class BracketAnimation {
public:
  using SlotView = BracketSlotView;
  using ShotView = BracketShotView;
  using View = BracketView;

  // STD_initializeBracket with the bracket STD_setupParticipants drew.
  BracketAnimation(BracketLayout layout, const Bracket& bracket);

  // The intro (STD_addBracketIntro): the grade's card over a dark board for 100 frames, then both
  // fading for 20 more. Ticks until introDone().
  void startIntro();
  [[nodiscard]] bool introDone() const { return intro_.done(); }

  // STD_addBracket: the board shows again and plays until finished().
  void show(BracketShow show);
  // One frame (the shots' and hit flashes' ticks, then STD_updateBracket).
  void tick();
  // STD_isBracketFinished.
  [[nodiscard]] bool finished() const { return board_.finished; }
  // STD_MATCH_RESULT once the partner's match is over.
  void matchOver(bool won) { board_.result = won ? 1 : -1; }

  [[nodiscard]] View view() const;
  // The sounds of bank 8 played since the last call (playSound(8, n)).
  std::vector<std::int32_t> takeSounds();

  // The original's frame counts.
  static constexpr std::int32_t IntroFrames = bracket::IntroFrames;

private:
  bracket::BracketBoard board_;
  bracket::BracketIntro intro_;
};

} // namespace dwe::game::tournament
