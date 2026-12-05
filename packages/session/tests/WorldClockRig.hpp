#pragma once

#include <GameSession.hpp>
#include <PartnerEffects.hpp>

#include <cstdint>

#include "session_fixture.hpp"

// What the co-op clock's tests share (apps/docs/architecture/coop-training.md): the game clock's
// frames and playing a session on.
namespace dwe::session::testing::world_clock {

inline constexpr std::int64_t FramesPerMinute = 20;
inline constexpr std::int64_t FramesPerHour = FramesPerMinute * 60;

inline game::partner::TrainingRequest hpCourse() {
  return {.place = "trn", .course = "hp"};
}

// Plays `seconds` of real time, tick by tick.
inline void run(GameSession& session, double seconds) {
  for (double passed = 0.0; passed < seconds; passed += Tick) {
    session.tick(Tick);
  }
}

} // namespace dwe::session::testing::world_clock
