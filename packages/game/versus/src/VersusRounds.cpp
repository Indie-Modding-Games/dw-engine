#include <VersusRounds.hpp>

#include <utility>

namespace dwe::game::versus {

void VersusRounds::submitInput(std::uint32_t input) {
  if (phase() == LinkPhase::Playing && lockstep() && !localResult_ && lockstep()->wantsInput()) {
    lockstep()->submit(input);
    sendInputs();
  }
}

void VersusRounds::finishRound(RoundResult result, std::uint64_t checksum) {
  if (phase() != LinkPhase::Playing || !lockstep() || localResult_) {
    return;
  }
  localResult_ = RoundOver{
      .round = series_.round(), .result = static_cast<std::int32_t>(result), .checksum = checksum};
  send(*localResult_);
  settleRound();
}

bool VersusRounds::roundCanStart() const {
  return phase() == LinkPhase::Playing && !lockstep() && !localResult_ && !series_.finished();
}

void VersusRounds::heardResult(const RoundOver& over) {
  remoteResult_ = over;
  heardOver();
  settleRound();
}

void VersusRounds::settleRound() {
  if (!localResult_ || !remoteResult_) {
    return;
  }
  const RoundOver local = *std::exchange(localResult_, std::nullopt);
  const RoundOver remote = *std::exchange(remoteResult_, std::nullopt);
  end();
  if (local.round != remote.round || local.result != remote.result ||
      local.checksum != remote.checksum) {
    fail(LinkFailure::Desync, LeaveReason::Desync);
    return;
  }
  series_.record(static_cast<RoundResult>(local.result));
  if (series_.finished()) {
    enter(LinkPhase::Finished);
  }
}

} // namespace dwe::game::versus
