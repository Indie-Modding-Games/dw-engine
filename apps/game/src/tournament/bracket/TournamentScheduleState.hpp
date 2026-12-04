#pragma once

#include <dwe/game/tournament/tournament.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>

namespace dwe::assets {
struct DigimonTable;
}
namespace dwe::session {
class GameSession;
class StoryAdapter;
class TournamentAdapter;
} // namespace dwe::session
namespace dwe::ui {
class Ui;
}

namespace dwe::app {

struct TournamentScheduleScreenDesc {
  // They must outlive the screen; without a tournament adapter that has registration rules the
  // story's routine 18 closes at once.
  session::TournamentAdapter* tournament = nullptr;
  session::GameSession* session = nullptr;
  session::StoryAdapter* story = nullptr;
  const assets::DigimonTable* species = nullptr;
  ui::Ui* ui = nullptr;
};

enum class SchedulePhase : std::uint8_t { Closed, Schedule, Peek, Question, Choice };

// What the registration shows and where its cursors are.
struct ScheduleState {
  SchedulePhase phase = SchedulePhase::Closed;
  game::tournament::Schedule schedule;
  std::size_t column = 0;
  std::size_t row = 0;
  // The cup picked and whether the partner is too strong for it (tournamentCheckFair).
  std::int32_t cup = 0;
  bool overlevel = false;
  // The choice's cursor: 0 enter, 1 don't.
  std::size_t choice = 0;
  // The receptionist (variable 254's NPC), by species, for the name over its lines.
  std::string owner;
  bool waiting = false;

  [[nodiscard]] const std::optional<game::tournament::ScheduleCell>& cell() const {
    return schedule.days.at(column).at(row);
  }
};

// The screen's settings on the tournament_schedule document, published with its revision.
void publishSchedule(const TournamentScheduleScreenDesc& desc, const ScheduleState& state);

} // namespace dwe::app
