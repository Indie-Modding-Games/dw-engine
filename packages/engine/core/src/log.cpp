#include <dwe/core/log.hpp>

#include <cstdio>
#include <mutex>
#include <print>
#include <string>
#include <vector>

#ifdef __ANDROID__
#include <android/log.h>
#endif

namespace dwe::core {
namespace {

struct Log {
  std::mutex mutex;
  std::vector<LogSink> sinks;
};

Log& theLog() {
  static Log log;
  return log;
}

} // namespace

void addLogSink(LogSink sink) {
  Log& log = theLog();
  std::scoped_lock lock{log.mutex};
  log.sinks.push_back(std::move(sink));
}

void writeLog(LogLevel level, std::string_view message) {
  Log& log = theLog();
  std::scoped_lock lock{log.mutex};
  std::println(stderr, "[{}] {}", logLevelName(level), message);
  // Windows buffers a redirected stderr fully: a hung game would lose its last lines.
  std::fflush(stderr);
#ifdef __ANDROID__
  // An Android app's stderr goes nowhere: logcat (`adb logcat -s dwe`) is where its log is read.
  constexpr int Priorities[] = {ANDROID_LOG_DEBUG, ANDROID_LOG_INFO, ANDROID_LOG_WARN,
                                ANDROID_LOG_ERROR};
  __android_log_write(Priorities[static_cast<int>(level)], "dwe", std::string{message}.c_str());
#endif
  for (const LogSink& sink : log.sinks) {
    sink(level, message);
  }
}

std::string_view logLevelName(LogLevel level) {
  switch (level) {
  case LogLevel::Debug:
    return "debug";
  case LogLevel::Info:
    return "info";
  case LogLevel::Warning:
    return "warning";
  case LogLevel::Error:
    return "error";
  }
  return "unknown";
}

} // namespace dwe::core
