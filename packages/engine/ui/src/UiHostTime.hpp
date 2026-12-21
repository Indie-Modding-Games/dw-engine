#pragma once

#include <UiHostTables.hpp>

namespace dwe::ui {

// The clock of the UI's animations and transitions, over the host's now_seconds.
class HostTime {
public:
  explicit HostTime(const HostTables& host) : host_{&host} {}

  // Seconds from a monotonic clock.
  [[nodiscard]] double seconds() const { return host_->now_seconds(host_->user); }

private:
  const HostTables* host_;
};

} // namespace dwe::ui
