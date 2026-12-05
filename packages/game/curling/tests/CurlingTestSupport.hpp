#pragma once

#include <CoreYaml.hpp>
#include <Curling.hpp>
#include <FileSystem.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::game::curling::testing {

using ruleset::Random;

inline constexpr std::int32_t Waiting = -1;
inline constexpr std::int32_t Out = -101;
inline constexpr std::int32_t Sliding = 1;
inline constexpr std::int32_t Up = -0x400; // toward the target (z down)
inline constexpr std::int32_t FrameCap = 4000;

inline std::string originalRulesText() {
  const auto bytes = assets::DiskFileSystem{}.readFile(std::filesystem::path{DWE_GAME_PACK} /
                                                       "rules" / "original" / "curling.yaml");
  REQUIRE(bytes);
  return {reinterpret_cast<const char*>(bytes->data()), bytes->size()};
}

inline CurlingRules originalRules() {
  const std::string text = originalRulesText();
  const auto node = core::parseYaml(text);
  REQUIRE(node);
  const ruleset::Section section{
      .name = "curling", .owner = "test", .file = "curling.yaml", .node = *node};
  const auto rules = parseCurlingRules(section);
  REQUIRE_MESSAGE(rules, (rules ? std::string{} : rules.error().message));
  return *rules;
}

// Every stone out of play.
inline AllTeams emptyRink() {
  AllTeams teams{};
  for (Team& team : teams) {
    for (Stone& stone : team.stones) {
      stone.state = Out;
      stone.weight = 30;
    }
  }
  return teams;
}

inline Stone sliding(Point at, std::int32_t speed, std::int32_t angle, std::int32_t type = 0,
                     std::int32_t weight = 30) {
  Stone stone;
  stone.state = Sliding;
  stone.type = type;
  stone.weight = weight;
  stone.speed = speed;
  stone.angle = angle;
  stone.position = at;
  stone.target = at;
  return stone;
}

// The rest of both racks waits from stone `from` on.
inline void racksWaitFrom(AllTeams& teams, std::size_t from) {
  for (std::size_t index = from; index < StonesPerTeam; ++index) {
    teams.at(PlayerTeam).stones.at(index).state = Waiting;
    teams.at(OpponentTeam).stones.at(index).state = Waiting;
  }
}

struct Heard {
  std::vector<CurlingEvent> events;
  void add(std::span<const CurlingEvent> more) {
    events.insert(events.end(), more.begin(), more.end());
  }
  [[nodiscard]] bool has(CurlingEvent::Kind kind, std::int32_t a, std::int32_t b) const {
    return std::ranges::any_of(events, [&](const CurlingEvent& event) {
      return event.kind == kind && event.a == a && event.b == b;
    });
  }
};

inline bool hasKind(std::span<const CurlingEvent> events, CurlingEvent::Kind kind) {
  return std::ranges::any_of(events,
                             [kind](const CurlingEvent& event) { return event.kind == kind; });
}

// Ticks until the throw has stopped (the match leaves Rolling), keeping the events.
inline Heard rollToStop(Match& match, Random& random) {
  Heard heard;
  for (std::int32_t frame = 0; frame < FrameCap && match.phase() == Phase::Rolling; ++frame) {
    heard.add(match.tick({}, random));
  }
  REQUIRE(match.phase() != Phase::Rolling);
  return heard;
}

// A match on an empty rink: put stones on `teams`, then start a phase with them.
struct RinkScene {
  CurlingRules rules = originalRules();
  Random random{7};
  Match match{rules, Opponent::Penguinmon, random};
  AllTeams teams = emptyRink();

  Stone& playerStone(std::size_t index = 0) { return teams.at(PlayerTeam).stones.at(index); }
  Stone& rivalStone(std::size_t index = 0) { return teams.at(OpponentTeam).stones.at(index); }
  [[nodiscard]] const Stone& placed(std::size_t team, std::size_t index = 0) const {
    return match.teams().at(team).stones.at(index);
  }
  void start(Phase phase, std::size_t team = PlayerTeam, std::size_t stone = 0) {
    match.setScene(teams, phase, static_cast<std::int32_t>(team), stone);
  }
  Heard roll() {
    start(Phase::Rolling);
    return rollToStop(match, random);
  }
  // The player's first stone in hand at the throwing mark.
  Stone& holdAtMark() {
    Stone& held = playerStone();
    held.state = 0;
    held.position = PlayerMark;
    return held;
  }
  // The rings after the player's second throw, with one rival stone thrown more.
  void readRingsAfterThreeThrows() {
    racksWaitFrom(teams, 2);
    teams.at(PlayerTeam).thrown = 1;
    teams.at(OpponentTeam).thrown = 2;
    start(Phase::Rings, PlayerTeam, 1);
  }
  // Ticks the tally to the next thrower, skipping it with confirm on frame 3 when `skip`.
  std::int32_t tallyToNextThrower(bool skip, Heard& heard) {
    std::int32_t frame = 0;
    for (; frame < FrameCap && match.phase() != Phase::NextThrower; ++frame) {
      CurlingButtons buttons;
      buttons.confirmPressed = skip && frame == 3;
      heard.add(match.tick(buttons, random));
    }
    REQUIRE(match.phase() == Phase::NextThrower);
    return frame;
  }
};

// Plays from the start to the first stone pick, taking "play" at the prompt; calls `each` after
// every frame.
template <typename Each>
void playToSelect(Match& match, Random& random, Each each) {
  for (std::int32_t frame = 0; frame < 400 && match.phase() != Phase::Select; ++frame) {
    CurlingButtons buttons;
    buttons.confirmPressed = match.phase() == Phase::Prompt && match.promptOption().has_value();
    each(match.tick(buttons, random));
  }
  REQUIRE(match.phase() == Phase::Select);
}

inline std::int32_t gap(const Stone& a, const Stone& b) {
  const double dx = a.position.x - b.position.x;
  const double dz = a.position.z - b.position.z;
  return static_cast<std::int32_t>(std::sqrt((dx * dx) + (dz * dz)));
}

} // namespace dwe::game::curling::testing
