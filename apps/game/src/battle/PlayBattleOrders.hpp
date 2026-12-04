#pragma once

#include <dwe/ui/ui.hpp>

#include "battle/BattleOrderPort.hpp"
#include "flow/PlayFlow.hpp"

namespace dwe::app {

class BattleOrders;

// The battle screen of the game the flow plays, ready while a game plays.
class PlayBattleOrders final : public BattleOrderPort {
public:
  explicit PlayBattleOrders(PlayFlow& flow) : flow_{&flow} {}

  [[nodiscard]] bool ready() const override { return flow_->playing() != nullptr; }
  [[nodiscard]] bool fighting() const override;
  void command(const ui::UiValue& number) override;
  void charge() override;
  void openBag() override;
  void closeBag() override;
  void throwItem(const ui::UiValue& slot) override;
  void useBag(const ui::UiValue& slot) override;
  void close() override;
  void endCount() override;
  void endCounted() override;

private:
  // Runs `order` on the playing game's battle screen; nothing without a game.
  template <class Order>
  void give(const Order& order);

  PlayFlow* flow_;
};

} // namespace dwe::app
