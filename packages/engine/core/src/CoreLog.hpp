#pragma once

#include <CoreMessage.hpp>
#include <ProcessLog.hpp>

#include <format>
#include <string_view>
#include <utility>

namespace dwe::core {

// The log is the process's (dwe::platform): one per process, written from every module.
using platform::LogLevel;
using platform::logLevelName;
using platform::LogSink;

// Adds a sink that receives every message from now on.
inline void addLogSink(LogSink sink) {
  platform::addProcessLogSink(std::move(sink));
}

// Writes a message to stderr and every sink.
inline void writeLog(LogLevel level, std::string_view message) {
  platform::writeProcessLog(level, message);
}

template <typename... Args>
void logDebug(std::format_string<Args...> format, Args&&... args) {
  writeLog(LogLevel::Debug, formatMessageWith(format.get(), std::make_format_args(args...)));
}

template <typename... Args>
void logInfo(std::format_string<Args...> format, Args&&... args) {
  writeLog(LogLevel::Info, formatMessageWith(format.get(), std::make_format_args(args...)));
}

template <typename... Args>
void logWarning(std::format_string<Args...> format, Args&&... args) {
  writeLog(LogLevel::Warning, formatMessageWith(format.get(), std::make_format_args(args...)));
}

template <typename... Args>
void logError(std::format_string<Args...> format, Args&&... args) {
  writeLog(LogLevel::Error, formatMessageWith(format.get(), std::make_format_args(args...)));
}

} // namespace dwe::core
