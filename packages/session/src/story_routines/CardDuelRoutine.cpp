#include <CardDuelAdapter.hpp>
#include <CoreLog.hpp>

#include "../story_scenes_context.hpp"
#include "routines.hpp"

namespace dwe::session {

// Routine 265, the engine's own: the card dispenser's patch asks for the mode in the operand
// variable (CardDuelMode). With the card pack the app opens the duel or the deck and the script
// waits until it closes; without it the routine answers NoPack and the section goes on.
namespace {

core::Result<game::story::RoutineStart> startCardDuel(StoryScenesContext& scenes,
                                                      game::story::RoutineNumber routine) {
  CardDuelAdapter* duels = scenes.setup.cardDuel;
  if (duels != nullptr && duels->data() != nullptr) {
    return scenes.requests.openScreen({.screen = StoryScreen::CardDuel,
                                       .routine = routine,
                                       .first = scenes.operand(),
                                       .second = 0,
                                       .waits = true});
  }
  core::logInfo("[card_duel] routine 265: no card pack, the dispenser says so");
  if (duels == nullptr) {
    return game::story::RoutineGoesOn{};
  }
  if (auto written = duels->answer(CardDuelAnswer::NoPack); !written) {
    return std::unexpected{written.error()};
  }
  return game::story::RoutineGoesOn{};
}

} // namespace

core::Result<void> registerCardDuelRoutine(StoryScenesContext& scenes) {
  return scenes.routines.registerRoutine(
      CardDuelRoutine,
      [&scenes](game::story::RoutineNumber routine) { return startCardDuel(scenes, routine); });
}

} // namespace dwe::session
