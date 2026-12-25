#include "tamer_look/TamerLookController.hpp"

#include <CoreLog.hpp>
#include <FieldFeature.hpp>
#include <GameSession.hpp>
#include <SessionProgress.hpp>

#include <algorithm>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "play/session/PlaySession.hpp"
#include "tamer_look/NewGameLook.hpp"

namespace dwe::app {

std::optional<TamerLookBook> readTamerLooks(const assets::VirtualFileSystem& files) {
  auto book = loadTamerLooks(files);
  if (!book) {
    core::logWarning("tamer look: {}; the tamer wears the base look", book.error().message);
    return std::nullopt;
  }
  return std::move(*book);
}

void publishTamerLook(ui::Ui& ui, const TamerLookBook& book, const session::TamerLook& look) {
  const std::vector<const TamerLookPart*> worn = wornParts(book, look);
  for (const std::string_view slot : TamerLookSlots) {
    const auto part = std::ranges::find(worn, slot, &TamerLookPart::slot);
    ui.setSetting(std::string{"tamer_look.part."}.append(slot),
                  part != worn.end() ? (*part)->name : std::string{});
    ui.setSetting(std::string{"tamer_look.choices."}.append(slot),
                  static_cast<double>(book.partsOf(slot).size() + 1));
  }
}

session::TamerLook steppedLook(const TamerLookBook& book, session::TamerLook look,
                               std::string_view slot, int direction) {
  const std::vector<const TamerLookPart*> parts = book.partsOf(slot);
  const auto count = static_cast<std::int32_t>(parts.size()) + 1;
  const auto chosen = look.find(slot);
  const auto at = chosen == look.end()
                      ? parts.end()
                      : std::ranges::find(parts, chosen->second, &TamerLookPart::id);
  const auto index = static_cast<std::int32_t>(at - parts.begin());
  const std::int32_t stepped = (((index + direction) % count) + count) % count;
  if (stepped == count - 1) {
    if (chosen != look.end()) {
      look.erase(chosen);
    }
  } else {
    look[std::string{slot}] = parts[static_cast<std::size_t>(stepped)]->id;
  }
  return look;
}

void TamerLookController::open() {
  book_ = readTamerLooks(deps_.files);
  const std::optional<session::TamerLook> look = worn();
  if (!book_ || book_->parts.empty() || !look) {
    return;
  }
  publishTamerLook(deps_.ui, *book_, *look);
  deps_.ui.show(TamerLookDocument, true);
}

void TamerLookController::next(const ui::UiValue& slot) {
  step(slot, 1);
}

void TamerLookController::previous(const ui::UiValue& slot) {
  step(slot, -1);
}

void TamerLookController::step(const ui::UiValue& slot, int direction) {
  const std::string* name = std::get_if<std::string>(&slot);
  if (!book_) {
    book_ = readTamerLooks(deps_.files);
  }
  const std::optional<session::TamerLook> look = worn();
  if (name == nullptr || !book_ || !look) {
    return;
  }
  wear(steppedLook(*book_, *look, *name, direction));
}

void TamerLookController::done() {
  deps_.ui.hide(TamerLookDocument);
  deps_.newGameLook.finish();
}

std::optional<session::TamerLook> TamerLookController::worn() const {
  if (const session::TamerLook* choice = deps_.newGameLook.choice(); choice != nullptr) {
    return *choice;
  }
  if (PlaySession* play = deps_.flow.playing(); play != nullptr) {
    return play->gameSession().progress().tamer().look;
  }
  return std::nullopt;
}

void TamerLookController::wear(const session::TamerLook& look) {
  if (session::TamerLook* choice = deps_.newGameLook.choice(); choice != nullptr) {
    *choice = look;
  } else if (PlaySession* play = deps_.flow.playing(); play != nullptr) {
    play->gameSession().progress().setTamerLook(look);
    if (auto shown = play->scene().parts().actors.speciesModels.showTamerLook(); !shown) {
      core::logWarning("tamer look: {}", shown.error().message);
    }
  }
  if (book_) {
    publishTamerLook(deps_.ui, *book_, look);
  }
}

} // namespace dwe::app
