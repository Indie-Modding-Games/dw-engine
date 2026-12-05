#include "rtc/RtcMailbox.hpp"

#include <nlohmann/json.hpp>
#include <rtc/rtc.h>

#include <utility>

namespace dwe::net {

// libdatachannel's C API reports errors as return codes and never throws, as the project's code is
// built without exceptions (apps/docs/adr/0007-no-exceptions.md). Its threads call these with the
// user pointer of each id.
struct RtcCallbacks {
  static RtcMailbox* mailboxOf(void* pointer) { return static_cast<RtcMailbox*>(pointer); }

  static void RTC_API onDescription(int /*pc*/, const char* sdp, const char* type, void* pointer) {
    if (RtcMailbox* box = mailboxOf(pointer)) {
      const std::scoped_lock lock{box->mutex_};
      box->toRelay_.push_back(nlohmann::json{{"description", sdp}, {"type", type}}.dump());
    }
  }

  static void RTC_API onCandidate(int /*pc*/, const char* candidate, const char* mid,
                                  void* pointer) {
    if (RtcMailbox* box = mailboxOf(pointer)) {
      const std::scoped_lock lock{box->mutex_};
      box->toRelay_.push_back(nlohmann::json{{"candidate", candidate}, {"mid", mid}}.dump());
    }
  }

  static void RTC_API onState(int /*pc*/, rtcState state, void* pointer) {
    if (RtcMailbox* box = mailboxOf(pointer)) {
      const std::scoped_lock lock{box->mutex_};
      box->route_ = static_cast<RtcRouteState>(state);
    }
  }

  static void RTC_API onChannel(int /*pc*/, int channel, void* pointer) {
    if (RtcMailbox* box = mailboxOf(pointer)) {
      const std::scoped_lock lock{box->mutex_};
      box->arrivedChannels_.push_back(channel);
    }
  }

  static void RTC_API onChannelOpen(int /*id*/, void* pointer) {
    if (const auto* lane = static_cast<const RtcMailbox::LaneBox*>(pointer)) {
      const std::scoped_lock lock{lane->mailbox->mutex_};
      lane->mailbox->open_.at(lane->lane) = true;
    }
  }

  static void RTC_API onChannelClosed(int /*id*/, void* pointer) {
    if (const auto* lane = static_cast<const RtcMailbox::LaneBox*>(pointer)) {
      const std::scoped_lock lock{lane->mailbox->mutex_};
      lane->mailbox->channelClosed_ = true;
    }
  }

  static void RTC_API onChannelMessage(int /*id*/, const char* message, int size, void* pointer) {
    const auto* lane = static_cast<const RtcMailbox::LaneBox*>(pointer);
    if (lane == nullptr || size < 0) {
      return;
    }
    const auto* bytes = reinterpret_cast<const std::uint8_t*>(message);
    Bytes copy{bytes, bytes + size};
    const std::scoped_lock lock{lane->mailbox->mutex_};
    lane->mailbox->messages_.at(lane->lane).push_back(std::move(copy));
  }
};

static_assert(static_cast<int>(RtcRouteState::Connected) == RTC_CONNECTED &&
              static_cast<int>(RtcRouteState::Failed) == RTC_FAILED &&
              static_cast<int>(RtcRouteState::Closed) == RTC_CLOSED);

void RtcMailbox::attachConnection(int connection) {
  rtcSetUserPointer(connection, this);
  rtcSetLocalDescriptionCallback(connection, RtcCallbacks::onDescription);
  rtcSetLocalCandidateCallback(connection, RtcCallbacks::onCandidate);
  rtcSetStateChangeCallback(connection, RtcCallbacks::onState);
  rtcSetDataChannelCallback(connection, RtcCallbacks::onChannel);
}

void RtcMailbox::attachChannel(int channel, std::size_t lane) {
  rtcSetUserPointer(channel, &lanes_.at(lane));
  rtcSetOpenCallback(channel, RtcCallbacks::onChannelOpen);
  rtcSetClosedCallback(channel, RtcCallbacks::onChannelClosed);
  rtcSetMessageCallback(channel, RtcCallbacks::onChannelMessage);
  if (rtcIsOpen(channel)) {
    const std::scoped_lock lock{mutex_};
    open_.at(lane) = true;
  }
}

RtcMailbox::Drained RtcMailbox::drain() {
  Drained drained;
  const std::scoped_lock lock{mutex_};
  drained.toRelay.swap(toRelay_);
  drained.arrivedChannels.swap(arrivedChannels_);
  drained.messages.swap(messages_);
  drained.open = open_;
  drained.channelClosed = channelClosed_;
  drained.route = route_;
  return drained;
}

} // namespace dwe::net
