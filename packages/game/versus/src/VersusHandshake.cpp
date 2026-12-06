#include <VersusHandshake.hpp>

#include <utility>

namespace dwe::game::versus {

VersusHandshake::VersusHandshake(Side side, Identity identity, LinkTimeouts timeouts)
    : side_{side}, identity_{std::move(identity)}, timeouts_{timeouts} {}

std::optional<LeaveReason> VersusHandshake::meet(const Identity& other) {
  peer_ = other;
  if (other.protocol != identity_.protocol) {
    return LeaveReason::ProtocolMismatch;
  }
  if (other.gameVersion != identity_.gameVersion) {
    return LeaveReason::VersionMismatch;
  }
  if (other.contentHash != identity_.contentHash) {
    return LeaveReason::ContentMismatch;
  }
  return std::nullopt;
}

void VersusHandshake::markOpen(net::Millis now) {
  if (!opened_) {
    opened_ = now;
  }
}

bool VersusHandshake::answerOverdue(net::Millis now) const {
  return now - *opened_ >= timeouts_.answer;
}

} // namespace dwe::game::versus
