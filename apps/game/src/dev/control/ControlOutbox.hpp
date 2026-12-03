#pragma once

#include <dwe/core/error.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "ControlHost.hpp"

namespace dwe::app {

// A reply line and the client it goes to.
struct ControlReply {
  std::uint64_t client = 0;
  std::string line;
};

// The replies of the control channel: those written now, those that wait for the logic to reach a
// tick (press, advance) and those that wait for a screenshot to be written.
class ControlOutbox {
public:
  void reply(std::uint64_t client, std::string_view id, std::string_view fields);
  void fail(std::uint64_t client, std::string_view id, std::string_view problem);
  // A reply with `fields` once the logic ran `until` ticks.
  void replyAt(std::uint64_t client, std::string_view id, std::uint64_t until, std::string fields);
  // A reply once the screenshot the returned callback hears of was written, or failed.
  [[nodiscard]] ControlShotDone replyOnShot(std::uint64_t client, std::string_view id);
  // The waiting replies that are due after a frame with the ticks run so far.
  void settle(std::uint64_t ticks);
  // A client left: its waiting replies are dropped.
  void forget(std::uint64_t client);
  std::vector<ControlReply> take();

private:
  struct TickWait {
    std::uint64_t client = 0;
    std::string id;
    std::uint64_t until = 0;
    std::string fields;
  };
  // A screenshot being taken; the renderer fills `result`.
  struct Shot {
    std::uint64_t client = 0;
    std::string id;
    std::optional<core::Result<std::string>> result;
  };

  std::vector<TickWait> waits_;
  std::vector<std::shared_ptr<Shot>> shots_;
  std::vector<ControlReply> replies_;
};

} // namespace dwe::app
