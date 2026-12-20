#pragma once

namespace dwe::ui {

// The clock of the UI's animations and transitions.
class HostTime {
public:
  HostTime() = default;
  HostTime(const HostTime&) = delete;
  HostTime& operator=(const HostTime&) = delete;
  HostTime(HostTime&&) = delete;
  HostTime& operator=(HostTime&&) = delete;
  virtual ~HostTime() = default;

  // Seconds from a monotonic clock.
  [[nodiscard]] virtual double seconds() const = 0;
};

} // namespace dwe::ui
