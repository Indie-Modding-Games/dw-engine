#include "flow/title/TitleScreen.hpp"

#include <utility>
#include <variant>

namespace dwe::app {

TitleScreen::TitleScreen(const assets::VirtualFileSystem& files, const Options& options,
                         bool keepsSaves, ui::Ui& ui, game::modes::ModeCatalog modes)
    : slots_(files, options, keepsSaves, ui, modes), menu_(ui, slots_),
      newGame_(files, options, ui, std::move(modes), menu_, start_) {}

void TitleScreen::hide() {
  menu_.hide();
  newGame_.randomizer().forget();
}

void TitleScreen::play() {
  if (slots_.keepsSaves()) {
    slots_.showList(SlotListMode::NewGame, true);
  } else {
    newGame_.begin(PlayStart{});
  }
}

void TitleScreen::answerDialog(const ui::UiValue& answer) {
  const bool* yes = std::get_if<bool>(&answer);
  TitleSlots::Answer outcome = slots_.answer(yes != nullptr && *yes);
  if (outcome.start) {
    newGame_.begin(std::move(outcome.start));
  } else if (outcome.back) {
    menu_.back();
  }
}

std::optional<PlayStart> TitleScreen::takeStart() {
  return std::exchange(start_, std::nullopt);
}

} // namespace dwe::app
