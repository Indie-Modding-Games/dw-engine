#include "rtc/RtcLinkStatus.hpp"

#include <CoreLog.hpp>

namespace dwe::net {

void RtcLinkStatus::fail(PeerFailure why) {
  core::logInfo("versus: the peer link failed ({})", static_cast<int>(why));
  state_ = PeerState::Failed;
  failure_ = why;
}

} // namespace dwe::net
