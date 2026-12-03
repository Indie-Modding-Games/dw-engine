#pragma once

#include <dwe/ui/ui.hpp>

namespace dwe::app {

// What the bag_use route asks of a fight: whether an item use belongs to the battle on screen (the
// watched co-op fight first, then the play's own) and, if so, to use it there. Anything else is a
// use from the field's bag.
class BattleBagPort {
public:
  class Null;

  BattleBagPort() = default;
  BattleBagPort(const BattleBagPort&) = delete;
  BattleBagPort& operator=(const BattleBagPort&) = delete;
  BattleBagPort(BattleBagPort&&) = delete;
  BattleBagPort& operator=(BattleBagPort&&) = delete;
  virtual ~BattleBagPort() = default;

  [[nodiscard]] virtual bool takesBagUse() const = 0;
  virtual void useInBattle(const ui::UiValue& value) = 0;
};

// Without battles every bag use is a field use.
class BattleBagPort::Null final : public BattleBagPort {
public:
  [[nodiscard]] bool takesBagUse() const override { return false; }
  void useInBattle(const ui::UiValue& /*value*/) override {}
};

} // namespace dwe::app
