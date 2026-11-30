#include "device_sensors.hpp"

#include "activity_methods.hpp"
#include "android_activity.hpp"
#include "sensor_fallbacks.hpp"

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
