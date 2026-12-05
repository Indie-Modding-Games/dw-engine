#include <ProcessLog.hpp>

#include <cstdio>
#include <mutex>
#include <print>
#include <vector>

#include "sinks/SystemLogSinks.hpp"

namespace dwe::platform {
namespace {

struct ProcessLog {
  std::mutex mutex;
  std::vector<LogSink> sinks = systemLogSinks();
};

ProcessLog& theLog() {
  static ProcessLog log;
  return log;
}

} // namespace

void addProcessLogSink(LogSink sink) {
  ProcessLog& log = theLog();
  std::scoped_lock lock{log.mutex};
  log.sinks.push_back(std::move(sink));
}

void writeProcessLog(LogLevel level, std::string_view message) {
  ProcessLog& log = theLog();
  std::scoped_lock lock{log.mutex};
  std::println(stderr, "[{}] {}", logLevelName(level), message);
  // Windows buffers a redirected stderr fully: a hung game would lose its last lines.
  std::fflush(stderr);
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

} // namespace dwe::platform
