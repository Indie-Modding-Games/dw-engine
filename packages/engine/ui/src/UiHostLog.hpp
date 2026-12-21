#pragma once

#include <UiHostTables.hpp>
#include <UiHostTypes.hpp>

#include <cstdint>
#include <format>
#include <string_view>

namespace dwe::ui {

enum class LogLevel : std::uint8_t { Debug, Info, Warning, Error };

// Where the backend writes what it reports, over the host's log table: the process log in dwe.
class HostLog {
public:
  explicit HostLog(const HostTables& host) : host_{&host} {}

  void write(LogLevel level, std::string_view message) const {
    host_->log->write(host_->user, static_cast<std::uint32_t>(level), message.data(),
                      static_cast<std::uint32_t>(message.size()));
  }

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

private:
  const HostTables* host_;
};

} // namespace dwe::ui
