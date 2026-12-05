#pragma once

#include <cstdint>

namespace dwe::ruleset {

// PCG32 (pcg-random.org, XSH RR): the step of a 64-bit state and the 32 bits it gives.
namespace pcg32 {

inline constexpr std::uint32_t OutputBits = 32;

constexpr std::uint32_t next(std::uint64_t& state) {
  constexpr std::uint64_t Multiplier = 6364136223846793005ULL;
  constexpr std::uint64_t Increment = 1442695040888963407ULL;
  constexpr std::uint32_t XorShift = 18;
  constexpr std::uint32_t OutputShift = 27;
  constexpr std::uint32_t RotationShift = 59;
  constexpr std::uint32_t RotationMask = 31;
  const std::uint64_t old = state;
  state = (old * Multiplier) + Increment;
  const auto xorShifted = static_cast<std::uint32_t>(((old >> XorShift) ^ old) >> OutputShift);
  const auto rotation = static_cast<std::uint32_t>(old >> RotationShift);
  return (xorShifted >> rotation) | (xorShifted << ((~rotation + 1U) & RotationMask));
}

} // namespace pcg32

// The original's generator, libc rand: the 32-bit state times 0x41C64E6D plus 0x3039, 15 bits out.
namespace libc_rand {

inline constexpr std::uint32_t OutputBits = 15;

constexpr std::uint32_t next(std::uint64_t& state) {
  constexpr std::uint64_t Multiplier = 0x41C64E6DULL;
  constexpr std::uint64_t Increment = 0x3039ULL;
  constexpr std::uint64_t StateMask = 0xFFFFFFFFULL;
  constexpr std::uint32_t OutputShift = 16;
  constexpr std::uint32_t OutputMask = 0x7FFFU;
  state = ((state * Multiplier) + Increment) & StateMask;
  return static_cast<std::uint32_t>(state >> OutputShift) & OutputMask;
}

} // namespace libc_rand

// The random numbers of the game rules: seedable, so a test or a simulation with the same seed
// plays the same game on every platform (the standard distributions differ between standard
// libraries, so none is used). The rulesets keep the original's probabilities and distributions,
// not its generator: the design owner decided on 2026-10-20 that the rolls need not repeat the
// original's bit for bit, so it rolls with PCG32.
// An oracle run can instead roll with the original's generator from the state the original had
// (original()), so that both sides take the same first decisions; never in a normal game.
class Random {
public:
  explicit Random(std::uint64_t seed) { reseed(seed); }

  // The original's generator (libc_rand) from its 32-bit state; next() then gives 15 bits and
  // below() rolls as math.c: randomLimit does.
  [[nodiscard]] static Random original(std::uint32_t state) {
    Random random{0};
    random.original_ = true;
    random.state_ = state;
    return random;
  }

  // Starts the sequence of a seed again.
  void reseed(std::uint64_t seed) {
    state_ = 0;
    next();
    state_ += seed;
    next();
  }

  // Where the sequence is, to save it with a game; restoreState goes on from there.
  [[nodiscard]] std::uint64_t state() const { return state_; }
  void restoreState(std::uint64_t state) { state_ = state; }

  // The next 32 random bits (15 with the original's generator).
  std::uint32_t next() { return original_ ? libc_rand::next(state_) : pcg32::next(state_); }

  // A whole number from 0 to limit - 1, as the original's roll of a limit (math.c: randomLimit); 0
  // when the limit is 0 or less. Like the original, a multiply and a shift rather than a remainder.
  std::int32_t below(std::int32_t limit) {
    if (limit <= 0) {
      return 0;
    }
    if (original_) {
      return static_cast<std::int32_t>(
          (static_cast<std::int64_t>(limit) * static_cast<std::int64_t>(next())) >>
          libc_rand::OutputBits);
    }
    return static_cast<std::int32_t>(
        (static_cast<std::uint64_t>(next()) * static_cast<std::uint64_t>(limit)) >>
        pcg32::OutputBits);
  }

  // Whether a roll of 100 falls under `percent`: true `percent` times in 100.
  bool chance(std::int32_t percent) { return below(PercentLimit) < percent; }

private:
  static constexpr std::int32_t PercentLimit = 100;

  std::uint64_t state_ = 0;
  bool original_ = false;
};

} // namespace dwe::ruleset
