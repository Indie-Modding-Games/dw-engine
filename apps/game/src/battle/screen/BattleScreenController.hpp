#pragma once

#include <CommandId.hpp>
#include <RouteTable.hpp>

#include <string_view>

#include "routes/CommandValues.hpp"

namespace dwe::app {

struct BattleScreenState;

// The battle document's commands (BattleScreen::controller): the strip's command, the finisher's
// charge, the bag (open, close, the throw of a slot and the bag's Use while a fight runs:
// inventory.c: tickInventoryUI throws in battle what the field feeds), the end box's close and its
// counts. Nothing is taken while the battle opens (BTL_handleBattleIntro reads no buttons) but a
// Folder battle's stance (an engine improvement): the partner can be held back before it charges.
class BattleScreenController {
public:
  static constexpr std::string_view Name = "battle_screen";

  explicit BattleScreenController(BattleScreenState& state) : s_{&state} {}

  static constexpr auto routes() {
    using contract::CommandId;
    using routing::as;
    using routing::hold;
    using routing::on;
    using Self = BattleScreenController;
    constexpr auto Opening = routing::when<&Self::opening>;
    return routing::commands(
        hold<CommandId::BattleCharge>(Opening), hold<CommandId::BattleBagOpen>(Opening),
        hold<CommandId::BattleThrow>(Opening),
        on<CommandId::BattleCommand>(&Self::command, as<NumberValue>),
        on<CommandId::BattleCharge>(&Self::charge), on<CommandId::BattleBagOpen>(&Self::openBag),
        on<CommandId::BattleBagClose>(&Self::closeBag),
        on<CommandId::BattleThrow>(&Self::throwItem, as<NumberValue>),
        on<CommandId::BagUse>(&Self::throwItem, routing::when<&Self::fightRuns>, as<NumberValue>),
        on<CommandId::BattleClose>(&Self::close), on<CommandId::BattleEndCount>(&Self::endCount),
        on<CommandId::BattleEndCounted>(&Self::endCounted));
  }

  // The strip's command (a game::battle::Command's number) for this player's own partner.
  void command(double number);
  void charge();
  void openBag();
  void closeBag();
  // The item of the bag's slot thrown to the partner.
  void throwItem(double slot);
  void close();
  // battle_ui.c: tickBitBox, renderPostBattleStatsBox: a point or a bit counted, and the bits all
  // in.
  void endCount();
  void endCounted();
  [[nodiscard]] bool opening() const;
  [[nodiscard]] bool fightRuns() const;

private:
  BattleScreenState* s_;
};

} // namespace dwe::app
