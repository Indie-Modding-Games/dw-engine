#include "rtc/RtcLanes.hpp"

#include <utility>

#include "rtc/RtcBusyKeeper.hpp"

namespace dwe::net {

void RtcLanes::deliver(std::array<std::deque<Bytes>, 2>& messages, Millis now) {
  for (std::size_t lane = 0; lane < messages.size(); ++lane) {
    for (Bytes& message : messages.at(lane)) {
      lastHeard_ = now;
      if (lane == 1 && message.size() == 1 && message.front() == RtcKeepAliveByte) {
        continue;
      }
      inbox_.at(lane).push_back(std::move(message));
    }
  }
}

std::optional<Bytes> RtcLanes::receive(std::size_t lane) {
  auto& inbox = inbox_.at(lane);
  if (inbox.empty()) {
    return std::nullopt;
  }
  Bytes message = std::move(inbox.front());
  inbox.pop_front();
  return message;
}

bool RtcLanes::keepAliveDue(Millis now) {
  if (now - lastSent_ < RtcKeepAliveEvery) {
    return false;
  }
  lastSent_ = now;
  return true;
}

} // namespace dwe::net
