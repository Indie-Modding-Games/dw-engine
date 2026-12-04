#include "commands/SharedCommands.hpp"

#include <dwe/core/log.hpp>
#include <dwe/core/message.hpp>

#include <string>

#include "core/ui/UiValueText.hpp"
#include "messages.hpp"

namespace dwe::app {
namespace {

void unanswered(contract::CommandId id, const ui::UiValue& value) {
  core::logWarning("{}", core::formatMessage(messages::UiCommandUnhandled,
                                             contract::commandName(id), uiValueText(value)));
}

} // namespace

void DialogAnswerController::answer(const ui::UiValue& value) {
  if (!targets_.ask([&value](DialogAnswerTarget& target) { return target.answerDialog(value); })) {
    unanswered(contract::CommandId::DialogAnswer, value);
  }
}

void MenuButtonController::press() {
  if (!targets_.ask([](MenuButtonTarget& target) { return target.pressMenu(); })) {
    unanswered(contract::CommandId::OpenMenu, {});
  }
}

void QuitController::quit() {
  if (!targets_.ask([](QuitTarget& target) { return target.quit(); })) {
    unanswered(contract::CommandId::Quit, {});
  }
}

void StoryController::ask(contract::CommandId id, const ui::UiValue& value) {
  const ui::UiCommand command{.name = std::string{contract::commandName(id)}, .value = value};
  if (!targets_.ask([&command](StoryTarget& target) { return target.answerStory(command); })) {
    unanswered(id, value);
  }
}

core::Result<void> SharedCommands::addRoutes(routing::CommandRouter& router) {
  if (auto added = router.add(dialog); !added) {
    return added;
  }
  if (auto added = router.add(menu); !added) {
    return added;
  }
  if (auto added = router.add(quit); !added) {
    return added;
  }
  return router.add(story);
}

} // namespace dwe::app
