#pragma once

#include <dwe/game/tournament/match_show.hpp>
#include <dwe/screens/battle_intro.hpp>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace dwe::app {

// What shows of a battle: its entrance, its banner, the fight, its end and the end's last frames
// with the HUD gone.
enum class VersusArenaPhase : std::uint8_t { Intro, Banner, Fight, Ending, Done };
// The end's steps (VS__deinitializeCombat): the time-up box, the letters with the winner's pose
// (or the drawn letters) and the frames after it.
enum class VersusArenaEndStep : std::uint8_t { TimeUp, Letters, Tail };

// What the arena shows around a battle: its entrance, its banner, its end and the score screen.
struct VersusArenaShow {
  VersusArenaPhase phase = VersusArenaPhase::Done;
  VersusArenaEndStep endStep = VersusArenaEndStep::Letters;
  std::int32_t endFrames = 0;
  std::optional<game::tournament::MatchIntro> intro;
  std::optional<screens::BattleIntro> banner;
  std::array<std::string, 2> names;
  std::optional<game::tournament::TimeUpNotice> timeUp;
  std::optional<game::tournament::VersusWinLetters> letters;
  std::optional<game::tournament::MatchLetters> drawLetters;
  std::optional<game::tournament::EndCamera> endCamera;
  // The series' winner's letters over the last score screen.
  std::optional<game::tournament::VersusWinLetters> finalLetters;
  std::optional<game::tournament::MatchLetters> finalDraw;
  bool scoring = false;
  double letterSeconds = 0.0;
  // The battle's end as last seen: who won, the damage each side dealt, where each one stands.
  std::optional<std::size_t> winner;
  std::array<std::int32_t, 2> lost{};
  std::array<game::tournament::ArenaPoint, 2> standing{};
  std::array<game::tournament::ShowBody, 2> bodies{};
  // The winner's pose clip and how long it runs (it starts again when it ends).
  std::size_t poseLength = 0;
  game::tournament::ShowView view{};
};

} // namespace dwe::app
