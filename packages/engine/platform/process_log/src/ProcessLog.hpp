#pragma once

#include <cstdint>
#include <functional>
#include <string_view>

// The process's log: one per process, like its stderr. Every module writes to it through
// <CoreLog.hpp>.
namespace dwe::platform {

enum class LogLevel : std::uint8_t { Debug, Info, Warning, Error };

// Receives every message written to the log.
using LogSink = std::function<void(LogLevel level, std::string_view message)>;

// Adds a sink that receives every message from now on.
void addProcessLogSink(LogSink sink);

// Writes a message to stderr, to the system's own log and to every sink.
void writeProcessLog(LogLevel level, std::string_view message);

// Returns the name of a level, as it appears in the log.
std::string_view logLevelName(LogLevel level);

} // namespace dwe::platform
