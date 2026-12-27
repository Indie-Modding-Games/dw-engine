#include <VersusWire.hpp>

#include <utility>

namespace dwe::game::versus {

void VersusWire::pollWire(net::Millis now) {
  now_ = now;
  link_->poll(now);
}

void VersusWire::send(const Message& message) {
  link_->send(net::Lane::Reliable, encode(message));
}

void VersusWire::fail(LinkFailure failure, std::optional<LeaveReason> tell, std::string species) {
  if (phase_ == LinkPhase::Failed) {
    return;
  }
  if (tell) {
    send(Leave{.reason = *tell, .speciesName = species});
    // It goes now: the screens may stop polling soon after.
    link_->poll(now_);
  }
  phase_ = LinkPhase::Failed;
  failure_ = failure;
  failedSpecies_ = std::move(species);
}

} // namespace dwe::game::versus
