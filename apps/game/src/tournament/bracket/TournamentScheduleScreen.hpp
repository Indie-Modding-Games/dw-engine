#pragma once

#include <CommandId.hpp>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "collections/CounterCupList.hpp"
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
// to enter. The field and the game time wait meanwhile. When a pack adds cups, the next-tab key
// opens the cup list, where a pack's cup is entered (apps/docs/modding/collections.md).
class TournamentScheduleScreen
    : public ActionMenuRoutes<TournamentScheduleScreen,
                              contract::CommandId::TournamentScheduleAction> {
public:
  explicit TournamentScheduleScreen(TournamentScheduleScreenDesc desc)
      : desc_(desc), cupList_({.session = desc.session,
                               .ui = desc.ui,
                               .tournament = desc.tournament,
                               .species = desc.species}) {}

  static constexpr auto routes() {
    constexpr auto whileOpen = routing::when<&TournamentScheduleScreen::active>;
    return routing::commands(
        routing::on<contract::CommandId::TournamentScheduleAction>(
            static_cast<void (TournamentScheduleScreen::*)(const ui::UiValue&)>(
                &TournamentScheduleScreen::onAction),
            whileOpen),
        routing::on<contract::CommandId::CollectionsEnterCup>(&TournamentScheduleScreen::enterCup,
                                                              whileOpen),
        routing::hold<contract::CommandId::OpenMenu>(whileOpen));
  }
  core::Result<void> addRoutes(auto& router) { return router.add(*this); }

  [[nodiscard]] bool active() const { return state_.phase != SchedulePhase::Closed; }
  void setCurlingCups(CurlingCupRunner* runner) { cupList_.setCurlingCups(runner); }
  // Takes the story's TournamentSchedule screen; false for any other screen.
  bool take(const session::StoryScreenRequest& request, const FieldFeature& scene);
  // The document sends each button as one action; the game's menu does not open over it.
  void act(std::string_view action);
  // Once per frame: publishes the screen, and tells the story once it closed.
  void update(session::StoryScenes& scenes);
  // Once per engine tick: the pause key (P) shows the cup under the cursor.
  void press(const input::InputState& input);
  // The pack's cup the counter took, once: the story's tournament plays it.
  std::optional<CupEntryRequest> takeCupEntry() { return std::exchange(entry_, std::nullopt); }
  // The cup list's pick (collections_enter_cup).
  void enterCup(const ui::UiValue& value);

private:
  void actInSchedule(std::string_view action);
  void pick();
  void answer(std::size_t option);
  void close();

  TournamentScheduleScreenDesc desc_;
  ScheduleState state_;
  CounterCupList cupList_;
  std::optional<CupEntryRequest> entry_;
};

} // namespace dwe::app
