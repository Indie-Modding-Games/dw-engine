#include <VersusWire.hpp>

namespace dwe::game::versus {

void VersusWire::pollWire(net::Millis now) {
  now_ = now;
  link_->poll(now);
}

void VersusWire::send(const Message& message) {
  link_->send(net::Lane::Reliable, encode(message));
}

void VersusWire::fail(LinkFailure failure, std::optional<LeaveReason> tell) {
  if (phase_ == LinkPhase::Failed) {
    return;
  }
  if (tell) {
    send(Leave{.reason = *tell});
    // It goes now: the screens may stop polling soon after.
    link_->poll(now_);
  }
  phase_ = LinkPhase::Failed;
  failure_ = failure;
}

} // namespace dwe::game::versus
