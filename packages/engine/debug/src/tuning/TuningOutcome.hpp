#pragma once

#include <CoreError.hpp>

#include <string>

namespace dwe::debug {

// What became of the tuning panel's last change: what an accepted one did, or why one was refused.
class TuningOutcome {
public:
  // Keeps and logs the outcome of a change: its status, or its error. Whether it was accepted.
  bool record(const core::Result<void>& outcome, std::string status);

  // The last refused change, or empty since the last accepted one.
  [[nodiscard]] const std::string& error() const { return error_; }
  // What the last accepted change did.
  [[nodiscard]] const std::string& status() const { return status_; }

private:
  std::string error_;
  std::string status_;
};

} // namespace dwe::debug
