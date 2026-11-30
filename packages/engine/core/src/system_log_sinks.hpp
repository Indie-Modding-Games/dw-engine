#pragma once

#include <dwe/core/log.hpp>

#include <vector>

namespace dwe::core {

// The sinks the system needs from the first message on (Android's logcat).
std::vector<LogSink> systemLogSinks();

} // namespace dwe::core
