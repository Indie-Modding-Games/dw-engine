#include <GameSession.hpp>
#include <MapDocument.hpp>
#include <SessionStoryMapEdits.hpp>
#include <StoryFigures.hpp>

#include <algorithm>
#include <cstdint>
#include <utility>
#include <variant>

#include "story_game_context.hpp"
#include "story_game_messages.hpp"

// The orders that move the figures of the map the field shows. As the other map edits, they wait
// until the field takes them (StoryGameOrders::takeMapEdits).
namespace dwe::session {

namespace {

namespace msg = story_game_messages;

using script::ApiCall;
using script::ApiValue;

// (figure id, x, z), in the map's own units.
core::Result<ApiValue> moveFigure(StoryGameContext& context, const ApiCall& call, bool slide) {
  const auto id = call.text(0);
  if (!id) {
    return std::unexpected{id.error()};
  }
  const auto x = call.integer(1);
  if (!x) {
    return std::unexpected{x.error()};
  }
  const auto z = call.integer(2);
  if (!z) {
    return std::unexpected{z.error()};
  }
  if (!std::in_range<std::int16_t>(*x) || !std::in_range<std::int16_t>(*z)) {
    return core::fail(msg::formatMessage(msg::FigureOutside, *id, *x, *z));
  }
  keepMapEdit(context, StoryFigureMove{.figure = assets::figureKeyOf(*id),
                                       .x = static_cast<std::int32_t>(*x),
                                       .z = static_cast<std::int32_t>(*z),
                                       .slide = slide});
  return ApiValue{};
}

// Whether a figure slides, or an order to move one still waits.
bool figuresMoving(const StoryGameContext& context) {
  return context.game().field().figuresSliding() ||
         std::ranges::any_of(context.mapEdits, [](const StoryMapEdit& edit) {
           return std::holds_alternative<StoryFigureMove>(edit);
         });
}

core::Result<ApiValue> rideFigure(StoryGameContext& context, const ApiCall& call) {
  const auto id = call.text(0);
  if (!id) {
    return std::unexpected{id.error()};
  }
  keepMapEdit(context, StoryFigureRide{.figure = assets::figureKeyOf(*id)});
  return ApiValue{};
}

} // namespace

core::Result<void> publishFigureOrders(script::ApiRegistry& api, StoryGameContext& context) {
  namespace names = story_figure_api;
  StoryGameContext* game = &context;
  return publishOrders(
      api,
      {{names::FigureMoveTo, [game](const ApiCall& call) { return moveFigure(*game, call, true); }},
       {names::FigurePlace, [game](const ApiCall& call) { return moveFigure(*game, call, false); }},
       {names::ResetFigures,
        [game](const ApiCall&) {
          keepMapEdit(*game, StoryFiguresHome{});
          return core::Result<ApiValue>{ApiValue{}};
        }},
       {names::FiguresMoving,
        [game](const ApiCall&) { return core::Result<ApiValue>{ApiValue{figuresMoving(*game)}}; }},
       {names::RideFigure, [game](const ApiCall& call) { return rideFigure(*game, call); }},
       {names::LeaveFigure,
        [game](const ApiCall&) {
          keepMapEdit(*game, StoryFigureRide{});
          return core::Result<ApiValue>{ApiValue{}};
        }},
       {names::RidingFigure, [game](const ApiCall&) {
          return core::Result<ApiValue>{ApiValue{game->game().field().ridingFigure()}};
        }}});
}

} // namespace dwe::session
