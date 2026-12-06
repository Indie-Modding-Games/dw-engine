#pragma once

#include <ClipMotion.hpp>
#include <Tournament.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "show/ShowTypes.hpp"

namespace dwe::game::tournament {

// The intro's clips (startAnimation): the stance it waits in and ends on, and the run.
inline constexpr std::uint32_t IntroStanceClip = 0x21;
inline constexpr std::uint32_t IntroRunClip = 0x23;
// The run's step a frame without the run clip's root motion (a port fallback).
inline constexpr std::int32_t IntroRunFallbackStep = 40;

// A fighter of the intro. `walkIn` is how far it runs toward the arena's centre (STD_runIntro:
// dist, negative for the rival, which runs the other way).
struct IntroFighter {
  ArenaPoint start;
  std::int32_t yaw = 0;
  std::int32_t walkIn = 0;
  ShowBody body;
  // The name's length in characters (strlen / 2 of the original's two-byte name; 10 for two
  // species, STD_tickIntroName).
  std::int32_t nameLength = 0;
  // HP, MP, offense, defense, speed and brains as the match starts.
  std::array<std::int32_t, 6> stats{};
  // The clip of its first technique (stats.base.moves): its pose at the end of the run.
  std::optional<std::uint32_t> poseClip;
  // Its clips' root motion; without the run's, it runs at IntroRunFallbackStep a frame.
  assets::ClipMotions clips;
};

// Where a fighter of the intro stands, its yaw and the clip it plays.
struct IntroFigure {
  ArenaPoint position;
  std::int32_t yaw = 0;
  std::uint32_t clip = IntroStanceClip;
  // Bumped each time the clip starts again.
  std::uint32_t starts = 0;
};

// The intro's two fighters (STD_placePlayer1, STD_placePlayer2): each stands at its start and
// moves along its clips' root motion toward its mark, where its run ends.
class IntroCast {
public:
  IntroCast(IntroFighter partner, IntroFighter rival);

  [[nodiscard]] const IntroFighter& fighter(std::size_t f) const { return fighters_.at(f).desc; }
  [[nodiscard]] ArenaPoint mark(std::size_t f) const { return fighters_.at(f).mark; }
  [[nodiscard]] const IntroFigure& figure(std::size_t f) const { return figures_.at(f); }
  void play(std::size_t f, std::uint32_t clip);
  [[nodiscard]] bool clipEnded(std::size_t f) const;
  // One frame of its clip, moving it along the clip's root motion.
  void stepClip(std::size_t f);
  // STD_setPostIntroPosition: straight to its mark.
  void putOnMark(std::size_t f) { figures_.at(f).position = fighters_.at(f).mark; }
  [[nodiscard]] ShowBones bonesOf(std::size_t f, const std::optional<ShowBones>& bones) const;

  static constexpr std::size_t Count = 2;

private:
  struct Fighter {
    IntroFighter desc;
    ArenaPoint mark;
  };

  std::array<Fighter, Count> fighters_;
  std::array<IntroFigure, Count> figures_{};
  std::array<std::size_t, Count> clipFrames_{};
};

} // namespace dwe::game::tournament
