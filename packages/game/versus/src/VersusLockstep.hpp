#pragma once

#include <NetLockstep.hpp>
#include <VersusWire.hpp>

#include <cstddef>
#include <deque>
#include <optional>

namespace dwe::game::versus {

// The lockstep of the battle that runs: its inputs on the unreliable lane, sent again every
// InputsEvery until acknowledged, and its checksums on the reliable lane, which must agree.
class VersusLockstep : protected VersusWire {
public:
  // How often the inputs message goes again while a battle runs.
  static constexpr net::Millis InputsEvery{50};

  // The battle that runs, if any.
  [[nodiscard]] net::Lockstep* lockstep() { return lockstep_ ? &*lockstep_ : nullptr; }
  [[nodiscard]] const net::Lockstep* lockstep() const { return lockstep_ ? &*lockstep_ : nullptr; }
  // Sends that the tick to play was played and left the battle with `checksum`.
  void playedTick(std::uint64_t checksum);

protected:
  explicit VersusLockstep(net::PeerLink& link) : VersusWire{link} {}
  void fail(LinkFailure failure, std::optional<LeaveReason> tell = std::nullopt,
            std::string species = {});
  // Starts the lockstep of battle `round`; the other side's checksums that waited for it go in.
  void begin(std::size_t side, std::uint32_t inputDelay, std::uint32_t round);
  // The battle settled: the other side's next checksums belong to the next one.
  void end();
  void sendInputs();
  void sendInputsWhenDue();
  void takeInputs(const net::Bytes& message);
  void takeChecksum(const net::Bytes& message);
  // The other side finished the battle that runs here.
  void heardOver() { remoteOver_ = true; }

private:
  std::optional<net::Lockstep> lockstep_;
  // The other side's checksums that came after it finished the battle that runs here.
  std::deque<net::Bytes> nextRound_;
  bool remoteOver_ = false;
  net::Millis lastInputs_{0};
};

} // namespace dwe::game::versus
