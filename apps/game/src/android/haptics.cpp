#include "haptics.hpp"

#include "activity_methods.hpp"
#include "android_activity.hpp"

namespace dwe::app::android {

void hapticTick() {
  static_cast<void>(callActivity<void>(activity_methods::Tick));
}

} // namespace dwe::app::android
