#include "platform/android/Haptics.hpp"

#include "platform/android/ActivityMethods.hpp"
#include "platform/android/AndroidActivity.hpp"

namespace dwe::app::android {

void hapticTick() {
  static_cast<void>(callActivity<void>(activity_methods::Tick));
}

} // namespace dwe::app::android
