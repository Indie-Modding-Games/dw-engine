#pragma once

#include <CommandId.hpp>
#include <dwe/ui/ui.hpp>

#include "battle/BattleBagPort.hpp"
#include "flow/PlayFlow.hpp"
#include "routes/CommandPort.hpp"

namespace dwe::app {

// The battle document's commands and the bag's Use in a fight: the watched co-op battle takes them
// while its view is up, else the play's own battle screen.
class BattleFightCommands final : public CommandPort, public BattleBagPort {
public:
  // `watched` is the co-op battle this player follows; nullptr without co-op.
  BattleFightCommands(PlayFlow& flow, CommandPort* watched) : flow_{&flow}, watched_{watched} {}

  [[nodiscard]] bool takes(contract::CommandId id) const override;
  void act(contract::CommandId id, const ui::UiValue& value) override;
  [[nodiscard]] bool takesBagUse() const override;
  void useInBattle(const ui::UiValue& value) override;

private:
  [[nodiscard]] bool watching(contract::CommandId id) const;

  PlayFlow* flow_;
  CommandPort* watched_;
};

} // namespace dwe::app
