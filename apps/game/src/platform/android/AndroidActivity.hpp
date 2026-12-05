#pragma once

#include <CoreError.hpp>

#include <string>

#include "platform/android/ActivityMethod.hpp"

namespace dwe::app::android {

// Calls a method of the app's activity over JNI; off Android, or when the call fails, the failure.
template <typename R, typename... Args>
[[nodiscard]] core::Result<R> callActivity(const ActivityMethod& method, const Args&... args);

extern template core::Result<void> callActivity<void>(const ActivityMethod&);
extern template core::Result<float> callActivity<float>(const ActivityMethod&);
extern template core::Result<int> callActivity<int>(const ActivityMethod&);
extern template core::Result<std::string> callActivity<std::string>(const ActivityMethod&);
extern template core::Result<std::string>
callActivity<std::string, std::string>(const ActivityMethod&, const std::string&);

} // namespace dwe::app::android
