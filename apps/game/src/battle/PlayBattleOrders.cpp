#include "battle/PlayBattleOrders.hpp"

#include "battle/screen/BattleScreen.hpp"
#include "play/session/PlaySession.hpp"

namespace dwe::app {

template <class Order>
void PlayBattleOrders::give(const Order& order) {
  if (PlaySession* play = flow_->playing(); play != nullptr) {
    BattleOrders orders = play->battleScreen().orders();
    order(orders);
  }
}

bool PlayBattleOrders::fighting() const {
  const PlaySession* play = flow_->playing();
  return play != nullptr && play->battleScreen().fighting();
}

void PlayBattleOrders::command(const ui::UiValue& number) {
  give([&number](BattleOrders& orders) { orders.command(number); });
}

void PlayBattleOrders::charge() {
  give([](BattleOrders& orders) { orders.charge(); });
}

void PlayBattleOrders::openBag() {
  give([](BattleOrders& orders) { orders.openBag(); });
}

void PlayBattleOrders::closeBag() {
  give([](BattleOrders& orders) { orders.closeBag(); });
}

void PlayBattleOrders::throwItem(const ui::UiValue& slot) {
  give([&slot](BattleOrders& orders) { orders.throwItem(slot); });
}

void PlayBattleOrders::useBag(const ui::UiValue& slot) {
  give([&slot](BattleOrders& orders) { orders.useBag(slot); });
}

void PlayBattleOrders::close() {
  give([](BattleOrders& orders) { orders.close(); });
}

void PlayBattleOrders::endCount() {
  give([](const BattleOrders& orders) { orders.endCount(); });
}

void PlayBattleOrders::endCounted() {
  give([](const BattleOrders& orders) { orders.endCounted(); });
}

} // namespace dwe::app
