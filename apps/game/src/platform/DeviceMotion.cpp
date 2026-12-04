#include "DeviceMotion.hpp"

#include <CommandId.hpp>

#include <algorithm>
#include <string>

#include "android/device_sensors.hpp"
#include "battle/screen/BattleScreen.hpp"
#include "play/session/PlaySession.hpp"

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
  for (int i = 0; i < fresh; ++i) {
    play->battleScreen().handle(
        ui::UiCommand{.name = std::string{contract::commandName(contract::CommandId::BattleCharge)},
                      .value = {}});
  }
}

} // namespace dwe::app
