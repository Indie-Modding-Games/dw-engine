#pragma once

#include <ProcessLog.hpp>

#include <vector>

namespace dwe::platform {

// The sinks the system needs from the first message on (Android's logcat).
std::vector<LogSink> systemLogSinks();

} // namespace dwe::platform
