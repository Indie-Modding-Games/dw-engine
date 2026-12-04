#pragma once

#include <CommandId.hpp>
#include <OptionalPort.hpp>
#include <RouteTable.hpp>
#include <dwe/ui/ui.hpp>

#include <string_view>

#include "battle/BattleBagPort.hpp"
#include "battle/BattleOrderPort.hpp"
#include "routes/CommandPort.hpp"

namespace dwe::app {

// The battle document's commands (contract battle.yaml) and the bag's Use in a fight: the watched
// co-op battle takes them while its view is up, else the play's own battle screen. Both ports are
// bound once their parts exist; until then the routes refuse their commands.
class BattleController final : public BattleBagPort {
public:
  static constexpr std::string_view Name = "battle";
  static constexpr auto routes() {
    using contract::CommandId;
    using C = BattleController;
    using routing::on;
    using routing::when;
    return routing::commands(
        on<CommandId::BattleCommand>(&C::command, when<&C::takes<CommandId::BattleCommand>>),
        on<CommandId::BattleCharge>(&C::charge, when<&C::takes<CommandId::BattleCharge>>),
        on<CommandId::BattleBagOpen>(&C::openBag, when<&C::takes<CommandId::BattleBagOpen>>),
        on<CommandId::BattleBagClose>(&C::closeBag, when<&C::takes<CommandId::BattleBagClose>>),
        on<CommandId::BattleThrow>(&C::throwItem, when<&C::takes<CommandId::BattleThrow>>),
        on<CommandId::BattleClose>(&C::close, when<&C::takes<CommandId::BattleClose>>),
        on<CommandId::BattleEndCount>(&C::endCount, when<&C::takes<CommandId::BattleEndCount>>),
        on<CommandId::BattleEndCounted>(&C::endCounted,
                                        when<&C::takes<CommandId::BattleEndCounted>>));
  }

  // `own` is the play's battle screen, `watched` the co-op battle this player follows; nullptr
  // unbinds either.
  void bind(BattleOrderPort* own, CommandPort* watched);

  template <contract::CommandId Id>
  [[nodiscard]] bool takes() const {
    return watching(Id) || own_->ready();
  }
  void command(const ui::UiValue& number);
  void charge();
  void openBag();
  void closeBag();
  void throwItem(const ui::UiValue& slot);
  void close();
  void endCount();
  void endCounted();

  [[nodiscard]] bool takesBagUse() const override;
  void useInBattle(const ui::UiValue& value) override;

private:
  [[nodiscard]] bool watching(contract::CommandId id) const { return watched_->takes(id); }
  // Hands the command to the watched battle when it takes it; false leaves it to the own one.
  bool toWatched(contract::CommandId id, const ui::UiValue& value);

  modules::OptionalPort<BattleOrderPort> own_;
  modules::OptionalPort<CommandPort> watched_;
};

} // namespace dwe::app
