#pragma once

namespace dwe::ui {

// The base of each group of calls a facet of the Ui forwards to the backend (UiBackend.hpp): a
// backend's part is neither copied nor moved, and goes with the backend.
class BackendCalls {
public:
  BackendCalls() = default;
  BackendCalls(const BackendCalls&) = delete;
  BackendCalls& operator=(const BackendCalls&) = delete;
  BackendCalls(BackendCalls&&) = delete;
  BackendCalls& operator=(BackendCalls&&) = delete;
  virtual ~BackendCalls() = default;
};

} // namespace dwe::ui
