#pragma once

#include <CommandId.hpp>
#include <RouteTable.hpp>
#include <Ui.hpp>

#include <string_view>

#include "commands/SharedCommandTargets.hpp"
#include "flow/PlayFlow.hpp"

namespace dwe::app {

class CoopLink;
class GameStarts;
class MenuFigures;
class TitleFlow;

// The title documents' commands while no game runs: each goes to the title screen, and a game it
// chose starts (TitleFlow::startChosen). The title's save dialog is a DialogAnswerTarget.
class TitleController final : public DialogAnswerTarget {
public:
  static constexpr std::string_view Name = "title";

  struct Deps {
    TitleFlow& title;
    const PlayFlow& play;
    CoopLink& coop;
    GameStarts& starts;
    const MenuFigures& figures;
  };

  explicit TitleController(const Deps& deps) : deps_(deps) {}

  static constexpr auto routes() {
    using contract::CommandId;
    using C = TitleController;
    using routing::on;
    constexpr auto atTitle = routing::when<&C::atTitle>;
    return routing::commands(
        on<CommandId::TitleLanding>(&C::take<CommandId::TitleLanding>, atTitle),
        on<CommandId::TitleOptions>(&C::take<CommandId::TitleOptions>, atTitle),
        on<CommandId::TitleOptionsBack>(&C::take<CommandId::TitleOptionsBack>, atTitle),
        on<CommandId::Play>(&C::take<CommandId::Play>, atTitle),
        on<CommandId::Continue>(&C::take<CommandId::Continue>, atTitle),
        on<CommandId::NewGamePlus>(&C::take<CommandId::NewGamePlus>, atTitle),
        on<CommandId::Erase>(&C::take<CommandId::Erase>, atTitle),
        on<CommandId::SlotsBack>(&C::take<CommandId::SlotsBack>, atTitle),
        on<CommandId::ChooseSlot>(&C::take<CommandId::ChooseSlot>, atTitle),
        on<CommandId::PlayWithoutSaving>(&C::take<CommandId::PlayWithoutSaving>, atTitle),
        on<CommandId::NewGameRules>(&C::take<CommandId::NewGameRules>, atTitle),
        on<CommandId::NewGameRulesBack>(&C::take<CommandId::NewGameRulesBack>, atTitle),
        on<CommandId::NewGameMode>(&C::take<CommandId::NewGameMode>, atTitle),
        on<CommandId::NewGameModeBack>(&C::take<CommandId::NewGameModeBack>, atTitle),
        on<CommandId::NewGameRandomizer>(&C::take<CommandId::NewGameRandomizer>, atTitle),
        on<CommandId::TitleSkinPicker>(&C::take<CommandId::TitleSkinPicker>, atTitle),
        on<CommandId::SkinPickerDone>(&C::take<CommandId::SkinPickerDone>, atTitle));
  }

  template <contract::CommandId Id>
  void take(const ui::UiValue& value) {
    run(Id, value);
  }
  [[nodiscard]] bool atTitle() const { return deps_.play.playing() == nullptr; }
  bool answerDialog(const ui::UiValue& answer) override;

private:
  void run(contract::CommandId id, const ui::UiValue& value);

  Deps deps_;
};

} // namespace dwe::app
