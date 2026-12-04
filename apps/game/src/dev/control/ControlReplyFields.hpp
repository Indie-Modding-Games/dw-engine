#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "ControlHost.hpp"

namespace dwe::app {

// The logic's pace as the channel drives it: the ticks run so far (as afterFrame last heard),
// whether it is paused, where the paused frames are drawn and the ticks still to run while paused.
struct ControlPace {
  std::uint64_t ticks = 0;
  bool paused = false;
  std::optional<double> drawAlpha;
  std::uint64_t pending = 0;
};

// The JSON fields of the replies, each after the reply's "ok" (a leading comma included).
[[nodiscard]] std::string namesJson(const std::vector<std::string>& names);
[[nodiscard]] std::string statusFields(const ControlStatus& status, const ControlPace& pace,
                                       const std::string& held);
[[nodiscard]] std::string liveFields(const ControlLive& live, const ControlPace& pace);
[[nodiscard]] std::string logTailFields(const ControlLogTail& tail);

} // namespace dwe::app
