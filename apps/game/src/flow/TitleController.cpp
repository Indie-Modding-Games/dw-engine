#include "flow/TitleController.hpp"

#include <dwe/core/log.hpp>

#include "core/ui/Messages.hpp"
#include "flow/TitleFlow.hpp"
#include "present/MenuFigures.hpp"

namespace dwe::app {
namespace {

using contract::CommandId;

void runOn(TitleScreen& title, CommandId id, const ui::UiValue& value) {
  switch (id) {
  case CommandId::TitleLanding:
    title.setLanding(value);
    break;
  case CommandId::TitleOptions:
    title.openOptions();
    break;
  case CommandId::TitleOptionsBack:
    title.closeOptions();
    break;
  case CommandId::Play:
    title.play();
    break;
  case CommandId::Continue:
    title.continueGame();
    break;
  case CommandId::Erase:
    title.erase();
    break;
  case CommandId::SlotsBack:
    title.slotsBack();
    break;
  case CommandId::ChooseSlot:
    title.chooseSlot(value);
    break;
  case CommandId::PlayWithoutSaving:
    title.playWithoutSaving();
    break;
  case CommandId::NewGameRules:
    title.chooseRules(value);
    break;
  case CommandId::NewGameRulesBack:
    title.rulesBack();
    break;
  case CommandId::NewGameMode:
    title.pickMode(value);
    break;
  case CommandId::NewGameModeBack:
    title.modeBack();
    break;
  case CommandId::NewGameRandomizer:
    title.randomizerAction(value);
    break;
  case CommandId::DialogAnswer:
    title.answerDialog(value);
    break;
  case CommandId::TitleSkinPicker:
    title.askSkin();
    break;
  case CommandId::SkinPickerDone:
    title.skinChosen();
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
