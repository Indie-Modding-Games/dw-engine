#pragma once

#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>

// The game's log in a file, for the platforms where the player has no terminal to read it from
// (Android: Settings > Disc > Share log). The log's sinks (core/log.hpp) write to stderr by
// default; this adds one that also writes every line to <folder>/dwe.log.
namespace dwe::app {

inline constexpr std::string_view LogFileName = "dwe.log";
inline constexpr std::string_view PreviousLogFileName = "dwe.prev.log";

// Starts the file: the log of the run before (dwe.log) becomes dwe.prev.log, and this run's lines
// go to a new dwe.log, flushed per line so a crash loses nothing. Does nothing the second time.
void startLogFile(const std::filesystem::path& folder);

// The last `maxBytes` of a log file (cut at a line start), or empty when it cannot be read.
[[nodiscard]] std::string readLogTail(const std::filesystem::path& file, std::size_t maxBytes);

} // namespace dwe::app
