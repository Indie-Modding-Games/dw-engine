#include <android/log.h>

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "../SystemLogSinks.hpp"

namespace dwe::platform {
namespace {

// Read with `adb logcat -s dwe`: an Android app's stderr goes nowhere.
constexpr const char* LogcatTag = "dwe";
constexpr std::array<int, 4> LogcatPriorities{ANDROID_LOG_DEBUG, ANDROID_LOG_INFO, ANDROID_LOG_WARN,
                                              ANDROID_LOG_ERROR};

void writeLogcat(LogLevel level, std::string_view message) {
  __android_log_write(LogcatPriorities.at(static_cast<std::size_t>(level)), LogcatTag,
                      std::string{message}.c_str());
}

} // namespace

std::vector<LogSink> systemLogSinks() {
  return {writeLogcat};
}

} // namespace dwe::platform
