#pragma once

#include <CoreLog.hpp>

#include <cstddef>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

namespace dwe::session::testing {

// How many log lines from now on pass `counts` (core::addLogSink; the sink lives as long as the
// log).
inline std::shared_ptr<const std::size_t>
countLogLines(std::function<bool(core::LogLevel, std::string_view)> counts) {
  auto count = std::make_shared<std::size_t>(0);
  core::addLogSink(
      [count, counts = std::move(counts)](core::LogLevel level, std::string_view message) {
        *count += counts(level, message) ? 1 : 0;
      });
  return count;
}

// How many log lines from now on contain a text.
inline std::shared_ptr<const std::size_t> countLogLinesWith(std::string_view text) {
  return countLogLines(
      [wanted = std::string{text}](core::LogLevel /*level*/, std::string_view message) {
        return message.contains(wanted);
      });
}

} // namespace dwe::session::testing
