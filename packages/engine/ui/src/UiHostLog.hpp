#pragma once

#include <UiHostTypes.hpp>

#include <cstdint>
#include <format>
#include <string_view>

namespace dwe::ui {

enum class LogLevel : std::uint8_t { Debug, Info, Warning, Error };

// Where the backend writes what it reports: the process log in dwe.
class HostLog {
public:
  HostLog() = default;
  HostLog(const HostLog&) = delete;
  HostLog& operator=(const HostLog&) = delete;
  HostLog(HostLog&&) = delete;
  HostLog& operator=(HostLog&&) = delete;
  virtual ~HostLog() = default;

  virtual void write(LogLevel level, std::string_view message) const = 0;

  template <typename... Args>
  void debug(std::format_string<Args...> format, Args&&... args) const {
    write(LogLevel::Debug, formatMessageWith(format.get(), std::make_format_args(args...)));
  }
  template <typename... Args>
  void info(std::format_string<Args...> format, Args&&... args) const {
    write(LogLevel::Info, formatMessageWith(format.get(), std::make_format_args(args...)));
  }
  template <typename... Args>
  void warning(std::format_string<Args...> format, Args&&... args) const {
    write(LogLevel::Warning, formatMessageWith(format.get(), std::make_format_args(args...)));
  }
  template <typename... Args>
  void error(std::format_string<Args...> format, Args&&... args) const {
    write(LogLevel::Error, formatMessageWith(format.get(), std::make_format_args(args...)));
  }
};

} // namespace dwe::ui
