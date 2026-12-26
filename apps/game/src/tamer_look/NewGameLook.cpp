#include "tamer_look/NewGameLook.hpp"

#include <utility>

#include "tamer_look/TamerLookController.hpp"

namespace dwe::app {

bool NewGameLook::waiting() {
  if (!std::exchange(asked_, true)) {
    const std::optional<TamerLookBook> book = readTamerLooks(*files_);
    if (book && !book->parts.empty()) {
      choice_.emplace();
      publishTamerLook(*ui_, *book, *choice_);
      ui_->show(TamerLookDocument, true);
    }
  }
  return choice_ && !done_;
}

void NewGameLook::reset() {
  if (choice_ && !done_) {
    ui_->hide(TamerLookDocument);
  }
  asked_ = false;
  done_ = false;
  choice_.reset();
}

} // namespace dwe::app
