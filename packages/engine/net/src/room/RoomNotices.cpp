#include "room/RoomNotices.hpp"

#include <CoreLog.hpp>

namespace dwe::net {

void RoomNotices::poll(const RoomIdentity& identity) {
  if (request_ == nullptr) {
    if (queued_.empty()) {
      return;
    }
    requestState_ = std::move(queued_.front());
    queued_.pop_front();
    request_ = std::make_unique<SignalRequest>(
        open_(stateUrl(server_, identity.code, identity.token, requestState_)));
  }
  request_->poll();
  if (!request_->done()) {
    return;
  }
  std::string error = request_->failed() ? std::string{"unreachable"} : request_->errorReason();
  // A room that already left the list (it expired, or its room removed it) is closed anyway.
  if (requestState_ == "closed" && error == "no-room") {
    error.clear();
  }
  if (requestState_ == "connected" && error == "bad-state") {
    connectedRefused_ = true;
  }
  if (error.empty()) {
    sent_.push_back(requestState_);
  } else {
    core::logWarning("rooms: the {} notice of room {} failed: {}", requestState_, identity.code,
                     error);
    error_ = std::move(error);
  }
  request_.reset();
  poll(identity);
}

bool RoomNotices::refreshDue(bool repeats, Millis now) {
  if (!repeats) {
    toldAt_.reset();
  } else if (!toldAt_) {
    toldAt_ = now;
  } else if (now - *toldAt_ >= RoomRefreshEvery && !pending()) {
    toldAt_ = now;
    return true;
  }
  return false;
}

} // namespace dwe::net
