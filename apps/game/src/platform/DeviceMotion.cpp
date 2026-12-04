#include "DeviceMotion.hpp"

#include <CommandId.hpp>

#include <algorithm>

#include "android/device_sensors.hpp"
#include "battle/screen/BattleScreen.hpp"
#include "play/session/PlaySession.hpp"
#include "routes/RouteRun.hpp"

namespace dwe::app {

DeviceMotion::DeviceMotion() : lastShakes_(android::deviceShakeCount()) {}

void DeviceMotion::update(PlaySession* play) {
  const int shakes = android::deviceShakeCount();
  if (shakes == lastShakes_) {
    return;
  }
  const int fresh = std::clamp(shakes - lastShakes_, 0, MaxShakesPerFrame);
  lastShakes_ = shakes;
  if (play == nullptr || !play->battleScreen().active()) {
    return;
  }
  BattleScreenController battle = play->battleScreen().controller();
  for (int i = 0; i < fresh; ++i) {
    static_cast<void>(routeCommand(battle, contract::CommandId::BattleCharge, {}));
  }
}

} // namespace dwe::app
