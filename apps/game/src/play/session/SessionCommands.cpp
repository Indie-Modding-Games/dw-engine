#include "play/session/SessionCommands.hpp"

#include <dwe/core/log.hpp>
#include <dwe/core/message.hpp>
#include <dwe/script/script_vm.hpp>
#include <dwe/session/story_adapter.hpp>

#include <cstddef>
#include <format>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "autotest/Autotest.hpp"
#include "battle_trigger.hpp"
#include "care_commands.hpp"
#include "core/ui/Messages.hpp"
#include "field/actors/SpriteCharacters.hpp"
#include "gym/training/GymScreen.hpp"
#include "inventory/field_items/FieldItemsScreen.hpp"
#include "partner/menu/PartnerMenu.hpp"
#include "partner_events.hpp"
#include "partner_set_command.hpp"
#include "place_command.hpp"
#include "play/session/PlaySettings.hpp"
#include "save/machine/SaveMachine.hpp"
#include "save_command.hpp"
#include "story_set_command.hpp"

namespace dwe::app {

void SessionCommands::drop(Autotest* autotest) {
  const auto dropped = [](std::string_view message) {
    core::logWarning("{}", core::formatMessage(message, messages::NoGame));
  };
  if (std::exchange(gift, std::nullopt)) {
    dropped(messages::GiveItemFailed);
  }
  if (std::exchange(use, std::nullopt)) {
    dropped(messages::UseItemFailed);
  }
  if (std::exchange(groundDrop, std::nullopt)) {
    dropped(messages::DropItemFailed);
  }
  if (std::exchange(battle, std::nullopt)) {
    dropped(messages::BattleStartFailed);
  }
  if (std::exchange(fight.win, false)) {
    dropped(messages::BattleWinFailed);
  }
  if (std::exchange(fight.lose, false)) {
    dropped(messages::BattleLoseFailed);
  }
  if (std::exchange(fight.timeUp, std::nullopt)) {
    dropped(messages::BattleTimeUpFailed);
  }
  if (!std::exchange(placements, {}).empty()) {
    dropped(messages::PlaceFailed);
  }
  if (std::exchange(warp, std::nullopt)) {
    dropped(messages::WarpFailed);
  }
  if (!std::exchange(storyWrites, {}).empty()) {
    dropped(messages::StorySetFailed);
  }
  if (!std::exchange(partnerWrites, {}).empty()) {
    dropped(messages::PartnerSetFailed);
  }
  if (!std::exchange(lessons, {}).empty()) {
    dropped(messages::LearnMoveFailed);
  }
  if (std::exchange(learnAll, false)) {
    dropped(messages::LearnAllFailed);
  }
  if (std::exchange(saveMachine, false)) {
    dropped(messages::SaveMachineFailed);
  }
  if (std::exchange(evolution, std::nullopt)) {
    dropped(messages::EvolveFailed);
  }
  if (std::exchange(gym, std::nullopt)) {
    dropped(messages::GymFailed);
  }
  modelCharacters.reset();
  if (care.pending()) {
    dropped(messages::CareCommandFailed);
    care = {};
  }
  if (save.pending()) {
    dropped(messages::SaveCommandFailed);
    save = {};
    if (autotest != nullptr) {
      autotest->fail(core::formatMessage(messages::SaveCommandFailed, messages::NoGame));
    }
  }
}

void SessionCommands::bind(script::ScriptVm& scripts) {
  scripts.bindCommand(GiveItemCommand, [this](std::string_view item) { gift = std::string{item}; });
  scripts.bindCommand(UseItemCommand, [this](std::string_view item) { use = std::string{item}; });
  scripts.bindCommand(DropItemCommand,
                      [this](std::string_view item) { groundDrop = std::string{item}; });
  scripts.bindCommand(BattleCommand, [this](std::string_view npcs) { battle = std::string{npcs}; });
  scripts.bindCommand(BattleWinCommand, [this](std::string_view) { fight.win = true; });
  scripts.bindCommand(BattleLoseCommand, [this](std::string_view) { fight.lose = true; });
  scripts.bindCommand(BattleTimeUpCommand,
                      [this](std::string_view side) { fight.timeUp = std::string{side}; });
  scripts.bindCommand(PlaceCommand,
                      [this](std::string_view where) { placements.emplace_back(where); });
  scripts.bindCommand(StorySetCommand,
                      [this](std::string_view what) { storyWrites.emplace_back(what); });
  scripts.bindCommand(PartnerSetCommand,
                      [this](std::string_view what) { partnerWrites.emplace_back(what); });
  scripts.bindCommand(LearnMoveCommand,
                      [this](std::string_view move) { lessons.emplace_back(move); });
  scripts.bindCommand(LearnAllCommand, [this](std::string_view) { learnAll = true; });
  scripts.bindCommand(EvolveCommand,
                      [this](std::string_view form) { evolution = std::string{form}; });
  care.bind(scripts);
  save.bind(scripts);
  scripts.bindCommand(SaveMachineCommand, [this](std::string_view) { saveMachine = true; });
  scripts.bindCommand(GymCommand, [this](std::string_view course) { gym = std::string{course}; });
  scripts.bindCommand(WarpCommand, [this](std::string_view where) { warp = std::string{where}; });
  scripts.bindCommand(ModelCharactersSetting,
                      [this](std::string_view value) { modelCharacters = value != "off"; });
}

} // namespace dwe::app
