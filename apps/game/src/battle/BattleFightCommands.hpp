#pragma once

#include <CommandId.hpp>
#include <dwe/ui/ui.hpp>

#include <memory>

#include "battle/BattleBagPort.hpp"
#include "flow/PlayFlow.hpp"
#include "routes/CommandPort.hpp"

namespace dwe::app {

// The battle document's commands and the bag's Use in a fight: the watched co-op battle takes them
// while its view is up, else the play's own battle.
class BattleFightCommands final : public CommandPort, public BattleBagPort {
public:
  // `watched` is the co-op battle this player follows; nullptr without co-op.
  BattleFightCommands(CommandPort& own, CommandPort* watched) : own_{&own}, watched_{watched} {}
  // Over the battle screen of the game the flow plays.
  [[nodiscard]] static std::unique_ptr<BattleFightCommands> create(PlayFlow& flow,
                                                                   CommandPort* watched);

  [[nodiscard]] bool takes(contract::CommandId id) const override;
  void act(contract::CommandId id, const ui::UiValue& value) override;
  [[nodiscard]] bool takesBagUse() const override;
  void useInBattle(const ui::UiValue& value) override;

private:
  [[nodiscard]] bool watching(contract::CommandId id) const;

  std::unique_ptr<CommandPort> ownedPlay_;
  CommandPort* own_;
  CommandPort* watched_;
};

// The battle screen of the game the flow plays: its commands while a game plays, the bag's Use
// while a fight runs.
class PlayBattleCommands final : public CommandPort {
public:
  explicit PlayBattleCommands(PlayFlow& flow) : flow_{&flow} {}

  [[nodiscard]] bool takes(contract::CommandId id) const override;
  void act(contract::CommandId id, const ui::UiValue& value) override;

private:
  PlayFlow* flow_;
};

} // namespace dwe::app
