#pragma once

#include <dwe/ui/ui.hpp>

namespace dwe::app {

// The play's own battle screen as the battle document's routes order it (BattleOrders): ready while
// a game plays, fighting while its fight runs.
class BattleOrderPort {
public:
  class Null;

  BattleOrderPort() = default;
  BattleOrderPort(const BattleOrderPort&) = delete;
  BattleOrderPort& operator=(const BattleOrderPort&) = delete;
  BattleOrderPort(BattleOrderPort&&) = delete;
  BattleOrderPort& operator=(BattleOrderPort&&) = delete;
  virtual ~BattleOrderPort() = default;

  [[nodiscard]] virtual bool ready() const = 0;
  [[nodiscard]] virtual bool fighting() const = 0;
  virtual void command(const ui::UiValue& number) = 0;
  virtual void charge() = 0;
  virtual void openBag() = 0;
  virtual void closeBag() = 0;
  virtual void throwItem(const ui::UiValue& slot) = 0;
  virtual void useBag(const ui::UiValue& slot) = 0;
  virtual void close() = 0;
  virtual void endCount() = 0;
  virtual void endCounted() = 0;
};

// Without a game nothing takes the battle's orders.
class BattleOrderPort::Null final : public BattleOrderPort {
public:
  [[nodiscard]] bool ready() const override { return false; }
  [[nodiscard]] bool fighting() const override { return false; }
  void command(const ui::UiValue& /*number*/) override {}
  void charge() override {}
  void openBag() override {}
  void closeBag() override {}
  void throwItem(const ui::UiValue& /*slot*/) override {}
  void useBag(const ui::UiValue& /*slot*/) override {}
  void close() override {}
  void endCount() override {}
  void endCounted() override {}
};

} // namespace dwe::app
