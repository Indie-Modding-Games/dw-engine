#include "flow/TitleController.hpp"

#include <CoreLog.hpp>

#include "core/ui/Messages.hpp"
#include "flow/TitleFlow.hpp"
#include "present/MenuFigures.hpp"

namespace dwe::app {
namespace {

using contract::CommandId;

void runOn(TitleScreen& title, CommandId id, const ui::UiValue& value) {
  switch (id) {
  case CommandId::TitleLanding:
    title.menu().setLanding(value);
    break;
  case CommandId::TitleOptions:
    title.menu().openOptions();
    break;
  case CommandId::TitleOptionsBack:
    title.menu().closeOptions();
    break;
  case CommandId::Play:
    title.play();
    break;
  case CommandId::Continue:
    title.continueGame();
    break;
  case CommandId::NewGamePlus:
    if (!title.slots().showPlusList()) {
      title.show();
    }
    break;
  case CommandId::Erase:
    title.slots().showList(SlotListMode::Erase, true);
    break;
  case CommandId::SlotsBack:
    title.menu().backFromList();
    break;
  case CommandId::ChooseSlot:
    title.slots().choose(value);
    break;
  case CommandId::PlayWithoutSaving:
    title.slots().chooseWithoutSaving();
    break;
  case CommandId::NewGameRules:
    title.newGame().chooseRules(value);
    break;
  case CommandId::NewGameRulesBack:
    title.newGame().back(NewGameRulesDocument);
    break;
  case CommandId::NewGameMode:
    title.newGame().pickMode(value);
    break;
  case CommandId::NewGameModeBack:
    title.newGame().back(NewGameModeDocument);
    break;
  case CommandId::NewGameRandomizer:
    title.newGame().randomizerAction(value);
    break;
  case CommandId::DialogAnswer:
    title.answerDialog(value);
    break;
  case CommandId::TitleSkinPicker:
    title.menu().askSkin();
    break;
  case CommandId::SkinPickerDone:
    title.menu().skinChosen();
    break;
  default:
    break;
  }
}

// The landing is sent each time the screen is entered or left, and every step of the randomizer's
// setup would flood the log: neither is a choice of the player's to log.
bool logged(CommandId id) {
  return id != CommandId::TitleLanding && id != CommandId::NewGameRandomizer;
}

} // namespace

void TitleController::run(CommandId id, const ui::UiValue& value) {
  runOn(deps_.title.screen(), id, value);
  if (logged(id)) {
    core::logInfo(messages::TitleCommand, contract::commandName(id));
  }
  deps_.title.startChosen(deps_.coop, deps_.starts, deps_.figures.saveFigureLoaded());
}

bool TitleController::answerDialog(const ui::UiValue& answer) {
  if (!atTitle()) {
    return false;
  }
  run(CommandId::DialogAnswer, answer);
  return true;
}

} // namespace dwe::app
