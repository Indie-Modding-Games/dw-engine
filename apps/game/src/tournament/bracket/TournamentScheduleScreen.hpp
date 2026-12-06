#pragma once

#include <CommandId.hpp>

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "core/ui/ActionMenuRoutes.hpp"
#include "tournament/bracket/TournamentScheduleState.hpp"

namespace dwe::input {
class InputState;
}
namespace dwe::session {
class StoryScenes;
struct StoryScreenRequest;
} // namespace dwe::session

namespace dwe::app {

class FieldFeature;

inline constexpr std::string_view TournamentScheduleDocument = "tournament_schedule";

// The registration at the arena's counter (call_routine 18 -> dget/dget.c: initTournamentSchedule,
// tickTournamentSchedule, initTournamentInfo), on the tournament_schedule document: the five days'
// schedule with the cups the partner may enter, a cup's text with the pause key (the original's
// Start), and once a cup is picked its text, the receptionist's question and the player's choice
// to enter. The field and the game time wait meanwhile.
class TournamentScheduleScreen
    : public ActionMenuRoutes<TournamentScheduleScreen,
                              contract::CommandId::TournamentScheduleAction> {
public:
  explicit TournamentScheduleScreen(TournamentScheduleScreenDesc desc) : desc_(desc) {}

  [[nodiscard]] bool active() const { return state_.phase != SchedulePhase::Closed; }
  // Takes the story's TournamentSchedule screen; false for any other screen.
  bool take(const session::StoryScreenRequest& request, const FieldFeature& scene);
  // The document sends each button as one action; the game's menu does not open over it.
  void act(std::string_view action);
  // Once per frame: publishes the screen, and tells the story once it closed.
  void update(session::StoryScenes& scenes);
  // Once per engine tick: the pause key (P) shows the cup under the cursor.
  void press(const input::InputState& input);

private:
  void actInSchedule(std::string_view action);
  void pick();
  void answer(std::size_t option);
  void close();
  void sound(std::int32_t sound) const;

  TournamentScheduleScreenDesc desc_;
  ScheduleState state_;
};

} // namespace dwe::app
