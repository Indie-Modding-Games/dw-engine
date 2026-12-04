#include "title_screen.hpp"

#include <CommandId.hpp>
#include <dwe/assets/digimon_table.hpp>
#include <dwe/assets/map_table.hpp>
#include <dwe/core/log.hpp>
#include <dwe/core/message.hpp>
#include <dwe/game/save/settings.hpp>
#include <dwe/ruleset/ruleset.hpp>
#include <dwe/ruleset/ruleset_values.hpp>
#include <dwe/screens/name_keys.hpp>
#include <dwe/session/slot_names.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "battle_trigger.hpp"
#include "common.hpp"
#include "field_scene.hpp"
#include "messages.hpp"
#include "session_start.hpp"
#include "title_options.hpp"

namespace dwe::app {
namespace {

std::uint64_t randomSeed() {
  std::random_device device;
  return (std::uint64_t{device()} << 32U) | device();
}

// The game pack's ruleset with the Ultimate to Mega step, which the new game's rules offer when the
// packs have it.
constexpr std::string_view MegaRuleset = "oculto_mega";
// The ruleset of every species as a partner (apps/docs/modules/game/extra-evolutions.md), which the
// new game's rules offer, on, when the packs have it.
constexpr std::string_view AllSpeciesRuleset = "todas";

bool hasRuleset(const assets::VirtualFileSystem& files, std::string_view id) {
  const std::vector<std::string> ids = ruleset::listRulesets(files);
  return std::ranges::find(ids, id) != ids.end();
}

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
    names.map = [maps](std::string_view id) { return mapNameKeyOf(*maps, id); };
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

TitleScreen::TitleScreen(const assets::VirtualFileSystem& files, const Options& options,
                         bool keepsSaves, ui::Ui& ui, game::modes::ModeCatalog modes)
    : ui_(&ui), storage_(saveStorageFor(options, keepsSaves)),
      slots_(slotsIn(files, storage_.get())),
      flow_(slots_ ? &*slots_ : nullptr, namesOf(files, options, modes)), modes_(std::move(modes)),
      fixedSeed_(options.seed), megaOffered_(hasRuleset(files, MegaRuleset)),
      allOffered_(hasRuleset(files, AllSpeciesRuleset)) {}

void TitleScreen::show() {
  showMenu(false);
}

void TitleScreen::showBoot() {
  landing_ = false;
  showMenu(true);
}

void TitleScreen::returnToCoop() {
  listShown_ = false;
  ui_->hide(SaveSlotsDocument);
  ui_->hide(DialogDocument);
  ui_->hide(NewGameRulesDocument);
  ui_->hide(NewGameModeDocument);
  ui_->setSetting("title.resume_coop", true);
  ui_->show(MainMenuDocument, true);
  ui_->setSetting("title.resume_coop", false);
}

void TitleScreen::showMenu(bool boot, bool afterSkinPicker) {
  listShown_ = false;
  landing_ = false;
  screens::ScreenSettings settings = flow_.titleSettings();
  // Read by the main menu as it shows (title.boot): whether it starts at the "Press Start" screen.
  settings.push_back({.name = "title.boot", .value = boot});
  // Whether it asks for the skin picker there first (title.skin_first), after its language box;
  // and whether the picker just closed, so it goes straight to "Press Start"
  // (title.after_skin_picker).
  settings.push_back({.name = "title.skin_first", .value = boot && skinPicker_.asks()});
  settings.push_back({.name = "title.after_skin_picker", .value = boot && afterSkinPicker});
  screens::publish(*ui_, settings, "save.revision");
  ui_->show(MainMenuDocument, true);
}

void TitleScreen::hide() {
  landing_ = false;
  if (optionsShown_) {
    optionsShown_ = false;
    ui_->hide(MenuDocument);
  }
  skinPicker_.hide(*ui_);
  ui_->hide(MainMenuDocument);
  ui_->hide(SaveSlotsDocument);
  ui_->hide(DialogDocument);
  ui_->hide(NewGameRulesDocument);
  ui_->hide(NewGameModeDocument);
  ui_->hide(NewGameRandomizerDocument);
  randomizerShown_ = false;
  for (const std::string_view document : OnlineDocuments) {
    ui_->hide(document);
  }
}

bool TitleScreen::handle(const ui::UiCommand& command) {
  // The co-op room's own Continue (net/CoopRooms.cpp) until it calls continueGame.
  if (contract::commandIdOf(command.name) != contract::CommandId::Continue) {
    return false;
  }
  continueGame();
  core::logInfo(messages::TitleCommand, command.name);
  return true;
}

void TitleScreen::askSkin() {
  // The main menu's language box closed (or there was none): the picker over black, the menu
  // hidden meanwhile, as each skin it previews may lay the menu out again.
  if (skinPicker_.show(*ui_)) {
    ui_->hide(MainMenuDocument);
  } else {
    showMenu(true, true);
  }
}

void TitleScreen::skinChosen() {
  // The skin is the player's now: on to the "Press Start" screen.
  if (skinPicker_.handle(ui::UiCommand{.name = std::string{SkinPickerDoneCommand}, .value = {}},
                         *ui_)) {
    showMenu(true, true);
  }
}

void TitleScreen::answerDialog(const ui::UiValue& answer) {
  const bool* yes = std::get_if<bool>(&answer);
  this->answer(yes != nullptr && *yes);
}

void TitleScreen::setLanding(const ui::UiValue& landing) {
  const bool* shown = std::get_if<bool>(&landing);
  landing_ = shown != nullptr && *shown;
}

void TitleScreen::openOptions() {
  showOptions();
}

void TitleScreen::closeOptions() {
  // Back from the options to the main menu, on its Options entry.
  optionsShown_ = false;
  ui_->hide(MenuDocument);
  ui_->hide(MainMenuDocument);
  show();
}

void TitleScreen::play() {
  if (flow_.keepsSaves()) {
    showList(SlotListMode::NewGame, true);
  } else {
    startOrAskRules(PlayStart{});
  }
}

void TitleScreen::continueGame() {
  showList(SlotListMode::Continue, true);
}

void TitleScreen::erase() {
  showList(SlotListMode::Erase, true);
}

void TitleScreen::slotsBack() {
  ui_->hide(SaveSlotsDocument);
  show();
}

void TitleScreen::chooseSlot(const ui::UiValue& entry) {
  const double* row = std::get_if<double>(&entry);
  if (row != nullptr && *row >= 0.0) {
    if (const auto dialog = flow_.choose(static_cast<std::size_t>(*row))) {
      showDialog(*dialog);
    }
  }
}

void TitleScreen::playWithoutSaving() {
  showDialog(flow_.chooseWithoutSaving());
}

void TitleScreen::answer(bool yes) {
  ui_->hide(DialogDocument);
  if (flow_.erasing()) {
    if (const auto notice = flow_.answerErase(yes)) {
      showDialog(*notice);
    } else {
      back();
    }
    return;
  }
  auto start = flow_.answer(yes);
  if (start) {
    // The list stayed behind the question; the game starts without it.
    ui_->hide(SaveSlotsDocument);
    startOrAskRules(std::move(start));
  } else {
    back();
  }
}

void TitleScreen::chooseRules(const ui::UiValue& ruleset) {
  const std::string* id = std::get_if<std::string>(&ruleset);
  ui_->hide(NewGameRulesDocument);
  if (pending_ && id != nullptr) {
    pending_->rulesetId = *id;
    finishNewGame();
  }
}

void TitleScreen::rulesBack() {
  ui_->hide(NewGameRulesDocument);
  pending_.reset();
  back();
}

void TitleScreen::pickMode(const ui::UiValue& mode) {
  const std::string* id = std::get_if<std::string>(&mode);
  if (pending_ && id != nullptr) {
    ui_->hide(NewGameModeDocument);
    chooseMode(*id);
  }
}

void TitleScreen::modeBack() {
  ui_->hide(NewGameModeDocument);
  pending_.reset();
  back();
}

void TitleScreen::randomizerAction(const ui::UiValue& action) {
  if (const std::string* step = std::get_if<std::string>(&action)) {
    handleRandomizer(*step);
  }
}

std::optional<PlayStart> TitleScreen::takeStart() {
  return std::exchange(start_, std::nullopt);
}

void TitleScreen::startFailed(const PlayStart& start, bool saveFailed) {
  showDialog(SaveFlow::startFailed(start, saveFailed));
}

void TitleScreen::showOptions() {
  // The pause menu's options page over the title (apps/docs/modules/apps/game.md, «Opciones en
  // partida»): the main menu stays behind it, its own box hidden, so the title's picture shows;
  // the page reads both settings as it shows.
  optionsShown_ = true;
  ui_->setSetting(MenuAtTitleSetting, true);
  ui_->setSetting(MenuStartPageSetting, std::string{"options"});
  ui_->show(MenuDocument, true);
  ui_->setSetting(MenuStartPageSetting, std::string{});
  ui_->setSetting(MenuAtTitleSetting, false);
}

void TitleScreen::showList(SlotListMode mode, bool fresh) {
  ui_->hide(MainMenuDocument);
  listShown_ = true;
  screens::publish(*ui_, flow_.open(mode), "save.slots.revision");
  ui_->show(SaveSlotsDocument, true, fresh ? ui::UiArguments{{"fresh", true}} : ui::UiArguments{});
}

void TitleScreen::showDialog(const SaveDialog& dialog) {
  ui_->hide(MainMenuDocument);
  // A question about a slot shows over the list it came from, as the original's boxes over its
  // menus.
  if (!listShown_) {
    ui_->hide(SaveSlotsDocument);
  }
  screens::publish(*ui_, dialogSettings(dialog, true), "dialog.revision");
  ui_->show(DialogDocument, true);
}

void TitleScreen::startOrAskRules(std::optional<PlayStart> start) {
  if (!start || start->load || !asksRules_) {
    start_ = std::move(start);
    return;
  }
  pending_ = std::move(start);
  ui_->hide(MainMenuDocument);
  ui_->hide(SaveSlotsDocument);
  if (modes_.asks()) {
    screens::publish(*ui_, modes_.settings(), "new_game_mode.revision");
    ui_->show(NewGameModeDocument, true);
    return;
  }
  if (const game::modes::GameMode* mode = modes_.catalog().defaultMode()) {
    chooseMode(mode->id);
    return;
  }
  showRules();
}

void TitleScreen::chooseMode(std::string_view mode) {
  if (modes_.choose(mode, *pending_) == NewGameModes::Next::Start) {
    finishNewGame();
    return;
  }
  showRules();
}

void TitleScreen::showRules() {
  screens::publish(*ui_,
                   {{.name = "new_game_rules.mega", .value = megaOffered_},
                    {.name = "new_game_rules.all", .value = allOffered_}},
                   "new_game_rules.revision");
  ui_->show(NewGameRulesDocument, true);
}

void TitleScreen::finishNewGame() {
  const game::modes::GameMode* mode =
      pending_ && pending_->modeId ? modes_.catalog().find(*pending_->modeId) : nullptr;
  if (mode == nullptr || !mode->randomizer || !asksRandomizer_) {
    start_ = std::exchange(pending_, std::nullopt);
    return;
  }
  randomizer_.open(fixedSeed_ ? *fixedSeed_ : randomSeed());
  showRandomizer();
}

void TitleScreen::showRandomizer() {
  randomizerShown_ = true;
  screens::publish(*ui_, randomizer_.settings(), "new_game_randomizer.revision");
  ui_->show(NewGameRandomizerDocument, true);
}

void TitleScreen::handleRandomizer(std::string_view action) {
  if (!pending_ || !randomizerShown_) {
    return;
  }
  switch (randomizer_.act(action)) {
  case NewGameRandomizer::Outcome::Changed:
    screens::publish(*ui_, randomizer_.settings(), "new_game_randomizer.revision");
    return;
  case NewGameRandomizer::Outcome::Start: {
    randomizerShown_ = false;
    ui_->hide(NewGameRandomizerDocument);
    const game::randomizer::RunSettings& run = randomizer_.run();
    if (run.active()) {
      pending_->randomizer = run;
      core::logInfo(messages::RandomizedRun, game::randomizer::runCode(run));
    }
    start_ = std::exchange(pending_, std::nullopt);
    return;
  }
  case NewGameRandomizer::Outcome::Back:
    randomizerShown_ = false;
    ui_->hide(NewGameRandomizerDocument);
    pending_.reset();
    back();
    return;
  }
}

void TitleScreen::type(std::string_view text, bool enter) {
  if (!takesText()) {
    return;
  }
  randomizer_.type(text, enter);
  screens::publish(*ui_, randomizer_.settings(), "new_game_randomizer.revision");
}

void TitleScreen::back() {
  if (listShown_) {
    showList(flow_.mode());
  } else {
    show();
  }
}

} // namespace dwe::app
