#include <CardMarket.hpp>
#include <CoreLog.hpp>

#include "../story_scenes_context.hpp"
#include "routines.hpp"

namespace dwe::session {

core::Result<void> registerCardMarketRoutine(StoryScenesContext& scenes) {
  return scenes.routines.registerRoutine(
      CardMarketRoutine,
      [&scenes](game::story::RoutineNumber routine) -> core::Result<game::story::RoutineStart> {
        const CardMarket* market = scenes.setup.cardMarket;
        if (market == nullptr || !market->active()) {
          core::logInfo("[card_market] routine 267: the shops sell no packs here");
          return game::story::RoutineGoesOn{};
        }
        return scenes.requests.openScreen({.screen = StoryScreen::CardMarket,
                                           .routine = routine,
                                           .first = scenes.operand(),
                                           .second = static_cast<std::int64_t>(CardMarketTab::Buy),
                                           .waits = true});
      });
}

} // namespace dwe::session
