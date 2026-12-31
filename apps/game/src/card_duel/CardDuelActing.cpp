#include "CardDuelActing.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <optional>

#include "core/settings/CardFiguresOptions.hpp"
#include "core/settings/UserConfig.hpp"

namespace dwe::app {

namespace {

struct FigureCall {
  std::string_view event;
  std::size_t side = 0;
  double seconds = 0.0;
};

std::optional<FigureCall> figureCallOf(std::string_view action) {
  constexpr std::array<std::string_view, 2> Sides{"you", "rival"};
  action.remove_prefix(FigureAction.size());
  const std::size_t afterEvent = action.find(':');
  const std::size_t afterSide = action.rfind(':');
  if (afterEvent == std::string_view::npos || afterSide == afterEvent) {
    return std::nullopt;
  }
  const auto side =
      std::ranges::find(Sides, action.substr(afterEvent + 1, afterSide - afterEvent - 1));
  const std::string_view digits = action.substr(afterSide + 1);
  int milliseconds = 0;
  const auto [end, error] =
      std::from_chars(digits.data(), digits.data() + digits.size(), milliseconds);
  if (side == Sides.end() || error != std::errc{} || end != digits.data() + digits.size()) {
    return std::nullopt;
  }
  return FigureCall{.event = action.substr(0, afterEvent),
                    .side = static_cast<std::size_t>(side - Sides.begin()),
                    .seconds = std::max(milliseconds, 0) / 1000.0};
}

} // namespace

void CardDuelActing::open(CardDuelLook& look, const UserConfig* config) {
  close(look);
  const bool live =
      config == nullptr || cardFiguresName(config->settings.cards.figures) == LiveCardFigures;
  if (actors_ != nullptr && look.cast && live) {
    look.figures = actors_->open(*look.cast);
  }
}

void CardDuelActing::close(CardDuelLook& look) {
  if (actors_ != nullptr) {
    actors_->close();
  }
  look.figures.reset();
}

bool CardDuelActing::act(std::string_view action, const CardDuelLook& look) {
  const bool event = action.starts_with(FigureAction);
  if (!event && action != FiguresReadyAction) {
    return false;
  }
  if (!look.figures) {
    return true;
  }
  if (!event) {
    actors_->show();
  } else if (const auto call = figureCallOf(action)) {
    actors_->happens(call->event, call->side, call->seconds);
  }
  return true;
}

} // namespace dwe::app
