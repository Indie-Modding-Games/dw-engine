#include "core/settings/CardFiguresOptions.hpp"

namespace dwe::app {

std::string_view cardFiguresName(const std::optional<std::string>& saved) {
  return saved == "still" ? "still" : LiveCardFigures;
}

void CardFiguresOptions::publish() {
  context_.ui.setSetting(CardFiguresSetting,
                         std::string{cardFiguresName(context_.config.settings.cards.figures)});
}

void CardFiguresOptions::change(const ui::UiValue& value) {
  if (const std::string* name = textOf(value); name != nullptr && cardFiguresName(*name) == *name) {
    context_.config.settings.cards.figures = *name;
  }
  publish();
  context_.keep([](PlaySession&) {});
}

} // namespace dwe::app
