#include "commands/SharedCommands.hpp"

#include <dwe/core/log.hpp>
#include <dwe/core/message.hpp>

#include <string>

#include "core/ui/Messages.hpp"

namespace dwe::app {
namespace {

void unanswered(contract::CommandId id, const ui::UiValue& value) {
  core::logWarning("{}", core::formatMessage(messages::UiCommandUnhandled,
                                             contract::commandName(id), ui::valueText(value)));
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

void StoryController::press(const StoryPress& press) {
  if (!targets_.ask([&press](StoryTarget& target) { return target.pressStory(press); })) {
    unanswered(storyCommandOf(press.key), press.option);
  }
}

void StoryController::write(const ui::UiValue& text) {
  const std::string* letters = std::get_if<std::string>(&text);
  if (letters == nullptr) {
    core::logWarning("naming box: {} takes a text",
                     contract::commandName(contract::CommandId::NamingWrite));
    return;
  }
  ask(contract::CommandId::NamingWrite, {.text = *letters, .erase = false, .accept = false});
}

void StoryController::ask(contract::CommandId id, const NamingAsk& naming) {
  if (!targets_.ask([&naming](StoryTarget& target) { return target.askNaming(naming); })) {
    unanswered(id, naming.text.empty() ? ui::UiValue{} : ui::UiValue{naming.text});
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
