#include "platform/android/DeviceSensors.hpp"

#include "platform/android/ActivityMethods.hpp"
#include "platform/android/AndroidActivity.hpp"
#include "platform/android/SensorFallbacks.hpp"

namespace dwe::app::android {

float foldAngle() {
  return callActivity<float>(activity_methods::FoldAngle).value_or(NoFoldAngle);
}

int deviceShakeCount() {
  return callActivity<int>(activity_methods::ShakeCount).value_or(NoShakes);
}

int batteryState() {
  return callActivity<int>(activity_methods::BatteryState).value_or(UnknownBatteryState);
}

} // namespace dwe::app::android
