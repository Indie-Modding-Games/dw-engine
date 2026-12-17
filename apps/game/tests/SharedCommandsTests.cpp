#include <CommandId.hpp>
#include <CommandRouter.hpp>
#include <FeatureScreen.hpp>
#include <ScreenStack.hpp>

#include <doctest/doctest.h>

#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "commands/SharedCommands.hpp"

namespace dwe::app {
namespace {

using Asked = std::vector<std::string_view>;

class RecordedTarget final : public DialogAnswerTarget,
                             public MenuButtonTarget,
                             public QuitTarget,
                             public StoryTarget {
public:
  RecordedTarget(std::string_view name, Asked& asked, bool takes)
      : name_{name}, asked_{&asked}, takes_{takes} {}

  bool answerDialog(const ui::UiValue& /*answer*/) override { return record(); }
  bool pressMenu() override { return record(); }
  bool quit() override { return record(); }
  bool pressStory(const StoryPress& press) override {
    commands.push_back(storyCommandOf(press.key));
    return record();
  }
  bool askNaming(const NamingAsk& ask) override {
    commands.push_back(ask.text.empty() ? contract::CommandId::NamingErase
                                        : contract::CommandId::NamingWrite);
    return record();
  }

  std::vector<contract::CommandId> commands;

private:
  bool record() {
    asked_->push_back(name_);
    return takes_;
  }

  std::string_view name_;
  Asked* asked_;
  bool takes_;
};

class RecordedScreen final : public modules::FeatureScreen, public DialogAnswerTarget {
public:
  RecordedScreen(Asked& asked, bool takes) : asked_{&asked}, takes_{takes} {}

  [[nodiscard]] std::string_view name() const override { return "screen"; }
  void press(const input::InputState& /*input*/) override {}
  bool answerDialog(const ui::UiValue& /*answer*/) override {
    asked_->push_back("screen");
    return takes_;
  }

private:
  Asked* asked_;
  bool takes_;
};

ui::UiCommand sharedSent(contract::CommandId id, ui::UiValue value = {}) {
  return {.name = std::string{contract::commandName(id)}, .value = std::move(value)};
}

struct Shared {
  modules::ScreenStack screens;
  SharedCommands commands{screens};
  routing::CommandRouter router{contract::CommandNames};

  Shared() { REQUIRE(commands.addRoutes(router).has_value()); }
};

} // namespace

TEST_CASE("dialog_answer asks the top screen, then the sleep, the game and the title") {
  Shared shared;
  Asked asked;
  RecordedTarget title{"title", asked, true};
  RecordedTarget play{"play", asked, false};
  RecordedTarget sleep{"sleep", asked, false};
  auto& targets = shared.commands.dialog.targets();
  targets.add(title, DialogAnswerOrder::Title);
  targets.add(play, DialogAnswerOrder::Play);
  targets.add(sleep, DialogAnswerOrder::Sleep);

  CHECK(shared.router.route(sharedSent(contract::CommandId::DialogAnswer, true)));
  CHECK(asked == Asked{"sleep", "play", "title"});

  asked.clear();
  RecordedScreen screen{asked, true};
  shared.screens.push(screen);
  CHECK(shared.router.route(sharedSent(contract::CommandId::DialogAnswer, false)));
  CHECK(asked == Asked{"screen"});

  asked.clear();
  shared.screens.remove(screen);
  targets.remove(sleep);
  CHECK(shared.router.route(sharedSent(contract::CommandId::DialogAnswer, true)));
  CHECK(asked == Asked{"play", "title"});
}

TEST_CASE("open_menu asks the game's gate first and the display last") {
  Shared shared;
  Asked asked;
  RecordedTarget display{"display", asked, true};
  RecordedTarget play{"play", asked, true};
  shared.commands.menu.targets().add(display, MenuButtonOrder::Display);
  shared.commands.menu.targets().add(play, MenuButtonOrder::Play);

  CHECK(shared.router.route(sharedSent(contract::CommandId::OpenMenu)));
  CHECK(asked == Asked{"play"});

  asked.clear();
  shared.commands.menu.targets().remove(play);
  CHECK(shared.router.route(sharedSent(contract::CommandId::OpenMenu)));
  CHECK(asked == Asked{"display"});
}

TEST_CASE("quit asks the game's question first and closes the app last") {
  Shared shared;
  Asked asked;
  RecordedTarget app{"app", asked, true};
  RecordedTarget play{"play", asked, false};
  shared.commands.quit.targets().add(app, QuitOrder::App);
  shared.commands.quit.targets().add(play, QuitOrder::Play);

  CHECK(shared.router.route(sharedSent(contract::CommandId::Quit)));
  CHECK(asked == Asked{"play", "app"});
}

TEST_CASE("the story's and naming's commands ask the opening's questions, then the game's boxes") {
  Shared shared;
  Asked asked;
  RecordedTarget play{"play", asked, true};
  RecordedTarget interview{"interview", asked, false};
  shared.commands.story.targets().add(play, StoryOrder::Play);
  shared.commands.story.targets().add(interview, StoryOrder::Interview);

  CHECK(shared.router.route(sharedSent(contract::CommandId::StoryChoose, 1.0)));
  CHECK(shared.router.route(sharedSent(contract::CommandId::NamingWrite, std::string{"a"})));
  CHECK(asked == Asked{"interview", "play", "interview", "play"});
  CHECK(play.commands == std::vector<contract::CommandId>{contract::CommandId::StoryChoose,
                                                          contract::CommandId::NamingWrite});
}

} // namespace dwe::app
