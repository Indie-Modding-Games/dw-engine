#include "CardDuelQuestion.hpp"

#include <utility>

#include "CardDuelCommand.hpp"

namespace dwe::app {

void CardDuelQuestion::ask(CardDuelAsk question) {
  asked = question;
  yes = question != CardDuelAsk::Leave;
}

std::optional<CardDuelAsk> CardDuelQuestion::answer(std::string_view action) {
  if (arrowStep(action) != 0) {
    yes = !yes;
    return std::nullopt;
  }
  const bool agreed = action == "yes" || (action == "confirm" && yes);
  if (!agreed && action != "no" && action != "confirm" && action != "cancel") {
    return std::nullopt;
  }
  const CardDuelAsk question = std::exchange(asked, CardDuelAsk::None);
  return agreed ? question : CardDuelAsk::None;
}

} // namespace dwe::app
