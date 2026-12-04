#include "flow/title/RandomizerStep.hpp"

#include <dwe/screens/screen_settings.hpp>

namespace dwe::app {

void RandomizerStep::open(std::uint64_t seed) {
  randomizer_.open(seed);
  shown_ = true;
  publish();
  ui_->show(NewGameRandomizerDocument, true);
}

NewGameRandomizer::Outcome RandomizerStep::act(std::string_view action) {
  const NewGameRandomizer::Outcome outcome = randomizer_.act(action);
  if (outcome == NewGameRandomizer::Outcome::Changed) {
    publish();
  } else {
    shown_ = false;
    ui_->hide(NewGameRandomizerDocument);
  }
  return outcome;
}

void RandomizerStep::type(std::string_view text, bool enter) {
  if (!takesText()) {
    return;
  }
  randomizer_.type(text, enter);
  publish();
}

void RandomizerStep::publish() {
  screens::publish(*ui_, randomizer_.settings(), "new_game_randomizer.revision");
}

} // namespace dwe::app
