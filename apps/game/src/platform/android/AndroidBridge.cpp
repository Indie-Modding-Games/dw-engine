#include "platform/android/AndroidBridge.hpp"

#include <string>

#include "platform/android/ActivityMethods.hpp"
#include "platform/android/AndroidActivity.hpp"

namespace dwe::app::android {

namespace {

// The activity answers "" when it did what was asked, else the problem.
core::Result<void> outcomeOf(const core::Result<std::string>& answer) {
  if (!answer) {
    return std::unexpected{answer.error()};
  }
  if (!answer->empty()) {
    return core::fail(*answer);
  }
  return {};
}

} // namespace

core::Result<void> restartToLauncher() {
  return outcomeOf(callActivity<std::string>(activity_methods::RestartToLauncher));
}

core::Result<void> setPreferredRefreshRate(int hertz) {
  return outcomeOf(
      callActivity<std::string>(activity_methods::SetPreferredRefreshRate, std::to_string(hertz)));
}

} // namespace dwe::app::android
