#include <VersusLockstep.hpp>

#include <utility>

namespace dwe::game::versus {

void VersusLockstep::playedTick(std::uint64_t checksum) {
  if (phase() != LinkPhase::Playing || !lockstep_) {
    return;
  }
  wire().send(net::Lane::Reliable, lockstep_->played(checksum));
  if (lockstep_->desyncAt()) {
    fail(LinkFailure::Desync, LeaveReason::Desync);
  }
}

void VersusLockstep::fail(LinkFailure failure, std::optional<LeaveReason> tell,
                          std::string species) {
  VersusWire::fail(failure, tell, std::move(species));
  lockstep_.reset();
}

void VersusLockstep::begin(std::size_t side, std::uint32_t inputDelay, std::uint32_t round) {
  lockstep_.emplace(side, inputDelay, round);
  std::deque<net::Bytes> waiting = std::exchange(nextRound_, {});
  for (const net::Bytes& message : waiting) {
    takeChecksum(message);
  }
}

void VersusLockstep::end() {
  lockstep_.reset();
  remoteOver_ = false;
}

void VersusLockstep::sendInputs() {
  // The inputs go again until the battle settles: the other side may still lack the last ones
  // after this side finished, and it finishes too only once it has them.
  wire().send(net::Lane::Unreliable, lockstep_->inputs());
  lastInputs_ = now();
}

void VersusLockstep::sendInputsWhenDue() {
  if (lockstep_ && now() - lastInputs_ >= InputsEvery) {
    sendInputs();
  }
}

void VersusLockstep::takeInputs(const net::Bytes& message) {
  // Inputs of another battle (run) are ignored by the lockstep; between battles they are dropped,
  // and the other side sends them again.
  if (!lockstep_ || message.empty() || message.front() != net::LockstepInputMessage) {
    return;
  }
  if (!lockstep_->receive(message)) {
    fail(LinkFailure::Damaged);
  }
}

void VersusLockstep::takeChecksum(const net::Bytes& message) {
  if (!lockstep_ || remoteOver_) {
    nextRound_.push_back(message);
    return;
  }
  if (!lockstep_->receive(message)) {
    fail(LinkFailure::Damaged);
    return;
  }
  if (lockstep_->desyncAt()) {
    fail(LinkFailure::Desync, LeaveReason::Desync);
  }
}

} // namespace dwe::game::versus
