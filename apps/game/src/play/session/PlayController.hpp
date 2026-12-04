#pragma once

#include <CommandId.hpp>
#include <RouteTable.hpp>
#include <dwe/ui/ui.hpp>

#include <string>
#include <string_view>

#include "commands/SharedCommandTargets.hpp"
#include "play/PlayEvents.hpp"

namespace dwe::app {

struct PlayParts;

// The game's answers to the player: the pause menu's save, to-title and quit entries, the island
// map's answers, the game's questions and notices, its menu gate and the story boxes' commands
// (SharedCommands).
class PlayController final : public DialogAnswerTarget,
                             public MenuButtonTarget,
                             public QuitTarget,
                             public StoryTarget {
public:
  explicit PlayController(PlayParts& parts) : parts_(parts) {}

  static constexpr std::string_view Name = "play";
  // The pause menu's save and back-to-title entries and the island map's answers.
  static constexpr auto routes() {
    using contract::CommandId;
    using C = PlayController;
    return routing::commands(routing::on<CommandId::QuickSave>(&C::quickSaveFromMenu),
                             routing::on<CommandId::ToTitle>(&C::askToTitle),
                             routing::on<CommandId::WorldMapAction>(&C::worldMapAction),
                             routing::on<CommandId::WorldMapGoTo>(&C::goToPlayer));
  }
  void quickSaveFromMenu();
  void askToTitle();
  void worldMapAction(const ui::UiValue& action);
  void goToPlayer(const ui::UiValue& player);

  // Answers the shared commands and hears the story lock's notices; detach undoes both.
  void attach();
  void detach();
  void onEvent(const StoryLockNoticed& notice) { showLockNotice(notice.textKey); }

  // The lock notice, the to-title and the quit questions (DialogAnswerOrder::Play).
  bool answerDialog(const ui::UiValue& answer) override;
  // The HUD's menu button follows Tab's gate; false once the menu may show (MenuButtonOrder::Play).
  bool pressMenu() override;
  // The pause menu's quit entry asks to save first (QuitOrder::Play).
  bool quit() override;
  // The story box's presses and the naming box's asks (StoryOrder::Play).
  bool pressStory(const StoryPress& press) override;
  bool askNaming(const NamingAsk& ask) override;

private:
  // Shows the story lock's message in the dialog, unless the dialog is on screen already.
  void showLockNotice(const std::string& textKey);
  // The pause menu's quick save (apps/docs/architecture/save-and-load.md, 3.8): writes the game to
  // its home slot, or the first empty manual slot for a playthrough that never saved; a notice
  // when there is no room or the write fails. The save indicator follows the write itself.
  // Whether the game was written.
  bool quickSave();

  PlayParts& parts_;
};

} // namespace dwe::app
