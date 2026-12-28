#include "flow/title/TitleSlots.hpp"

#include <CoreLog.hpp>
#include <DigimonTable.hpp>
#include <FieldFeature.hpp>
#include <MapTable.hpp>
#include <NameKeys.hpp>
#include <Ruleset.hpp>
#include <RulesetValues.hpp>
#include <SaveSettings.hpp>
#include <SessionSlotNames.hpp>

#include <algorithm>
#include <cstddef>
#include <memory>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "battle_trigger.hpp"
#include "common.hpp"
#include "core/ui/Messages.hpp"
#include "flow/title/TitleDocuments.hpp"
#include "session_start.hpp"

namespace dwe::app {
namespace {

// The names of the saves' species and maps in the packs' tables; a table the packs lack leaves its
// IDs unnamed.
SaveNames namesOf(const assets::VirtualFileSystem& files, const Options& options,
                  const game::modes::ModeCatalog& modes) {
  SaveNames names;
  auto modeNames = std::make_shared<std::vector<std::pair<std::string, std::string>>>();
  for (const game::modes::GameMode& mode : modes.modes()) {
    modeNames->emplace_back(mode.id, mode.nameKey);
  }
  names.mode = [modeNames](std::string_view id) {
    const auto found =
        std::ranges::find(*modeNames, id, &std::pair<std::string, std::string>::first);
    return found == modeNames->end() ? std::string{} : found->second;
  };
  auto rulesets = std::make_shared<const std::vector<std::string>>(ruleset::listRulesets(files));
  names.rulesetInstalled = [rulesets](std::string_view id) {
    return std::ranges::find(*rulesets, id) != rulesets->end();
  };
  if (auto rules = ruleset::loadRuleset(files, options.ruleset)) {
    if (auto table = speciesTable(files, *rules)) {
      auto species = std::make_shared<const assets::DigimonTable>(std::move(*table));
      names.species = [species](std::string_view id) {
        return screens::NameKeys{species.get(), nullptr, nullptr}.species(id);
      };
    }
  }
  if (auto table = assets::loadMapTable(files)) {
    auto maps = std::make_shared<const assets::MapTable>(std::move(*table));
    names.map = [maps](std::string_view id) { return screens::mapNameKeyOf(*maps, id); };
  }
  return names;
}

// The slots in the saves folder, with the packs' save settings; nothing without a folder.
std::optional<game::save::SaveSlots> slotsIn(const assets::VirtualFileSystem& files,
                                             game::save::SaveStorage* storage) {
  if (storage == nullptr) {
    return std::nullopt;
  }
  const auto settings = game::save::loadSaveSettings(files);
  if (!settings) {
    core::logWarning(messages::CannotReadSaveSettings, settings.error().message);
    return std::nullopt;
  }
  game::save::SaveSlots slots{*storage, *settings};
  slots.setSummaryReader(session::summaryFromSections);
  return slots;
}

} // namespace

TitleSlots::TitleSlots(const assets::VirtualFileSystem& files, const Options& options,
                       bool keepsSaves, ui::Ui& ui, const game::modes::ModeCatalog& modes)
    : ui_(&ui), storage_(saveStorageFor(options, keepsSaves)),
      slots_(slotsIn(files, storage_.get())),
      flow_(slots_ ? &*slots_ : nullptr, namesOf(files, options, modes)) {}

void TitleSlots::showList(SlotListMode mode, bool fresh) {
  if (fresh) {
    carry_.reset();
  }
  ui_->hide(MainMenuDocument);
  listShown_ = true;
  screens::publish(*ui_, flow_.open(mode), "save.slots.revision");
  ui_->show(SaveSlotsDocument, true, fresh ? ui::UiArguments{{"fresh", true}} : ui::UiArguments{});
}

bool TitleSlots::showPlusList() {
  std::optional<ClearedSave> cleared = flow_.clearedSave();
  if (!cleared || !keepsSaves()) {
    return false;
  }
  showList(SlotListMode::NewGame, true);
  carry_ = std::move(cleared);
  return true;
}

void TitleSlots::choose(const ui::UiValue& entry) {
  const double* row = std::get_if<double>(&entry);
  if (row != nullptr && *row >= 0.0) {
    if (const auto dialog = flow_.choose(static_cast<std::size_t>(*row))) {
      showDialog(*dialog);
    }
  }
}

void TitleSlots::chooseWithoutSaving() {
  showDialog(flow_.chooseWithoutSaving());
}

TitleSlots::Answer TitleSlots::answer(bool yes) {
  ui_->hide(DialogDocument);
  if (flow_.erasing()) {
    if (const auto notice = flow_.answerErase(yes)) {
      showDialog(*notice);
      return {};
    }
    return {.start = std::nullopt, .back = true};
  }
  auto start = flow_.answer(yes);
  if (!start) {
    return {.start = std::nullopt, .back = true};
  }
  if (carry_ && !start->load) {
    start->carryFrom = carry_->slot;
    start->rulesetId = carry_->rulesetId;
    if (!carry_->mode.empty()) {
      start->modeId = carry_->mode;
    }
  }
  // The list stayed behind the question; the game starts without it.
  ui_->hide(SaveSlotsDocument);
  return {.start = std::move(start)};
}

bool TitleSlots::back() {
  if (!listShown_) {
    return false;
  }
  showList(flow_.mode());
  return true;
}

void TitleSlots::startFailed(const PlayStart& start, bool saveFailed, std::string_view cause) {
  showDialog(SaveFlow::startFailed(start, saveFailed, cause));
}

void TitleSlots::showDialog(const SaveDialog& dialog) {
  ui_->hide(MainMenuDocument);
  // A question about a slot shows over the list it came from, as the original's boxes over its
  // menus.
  if (!listShown_) {
    ui_->hide(SaveSlotsDocument);
  }
  screens::publish(*ui_, dialogSettings(dialog, true), "dialog.revision");
  ui_->show(DialogDocument, true);
}

} // namespace dwe::app
