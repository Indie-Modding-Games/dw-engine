#include <CardMarket.hpp>
#include <CoreLog.hpp>

#include "../story_scenes_context.hpp"
#include "routines.hpp"

namespace dwe::session {

namespace {

core::Result<game::story::RoutineStart> answerCollector(StoryScenesContext& scenes,
                                                        std::int64_t value) {
  if (auto written = scenes.state().setVariable(scenes.rules.operandVariable, value); !written) {
    return std::unexpected{written.error()};
  }
  return game::story::RoutineGoesOn{};
}

} // namespace

core::Result<void> registerCollectorRoutines(StoryScenesContext& scenes) {
  if (auto added = scenes.routines.registerRoutine(
          CollectorOfferRoutine,
          [&scenes](game::story::RoutineNumber) -> core::Result<game::story::RoutineStart> {
            const CardMarket* market = scenes.setup.cardMarket;
            const auto collector = static_cast<std::int32_t>(scenes.operand());
            const auto offer =
                market != nullptr ? market->collectors().offer(collector) : CollectorOffer::Nothing;
            return answerCollector(scenes, static_cast<std::int64_t>(offer));
          });
      !added) {
    return added;
  }
  return scenes.routines.registerRoutine(
      CollectorTradeRoutine,
      [&scenes](game::story::RoutineNumber) -> core::Result<game::story::RoutineStart> {
        CardMarket* market = scenes.setup.cardMarket;
        const auto collector = static_cast<std::int32_t>(scenes.operand());
        return answerCollector(scenes,
                               market != nullptr && market->collectors().trade(collector) ? 1 : 0);
      });
}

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
