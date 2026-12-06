#pragma once

#include <CoreError.hpp>
#include <NetDatagram.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <span>

#include "lockstep/LockstepChecksums.hpp"
#include "lockstep/LockstepInputs.hpp"
#include "lockstep/LockstepMessages.hpp"

namespace dwe::net {

// A deterministic simulation run on two machines in step: each side gives only its own inputs,
// each scheduled `inputDelay` ticks ahead so it has time to arrive, and a tick is played once both
// inputs of it are known. After each tick both sides send a checksum of their state; the first
// tick where they differ is a desync, which ends the run. The ticks before the delay have no input
// (0) on either side. It sends nothing itself. The inputs travel on the unreliable lane: each
// inputs() message carries every input of this side the peer has not acknowledged yet (up to
// MaxInputsPerMessage) and what this side holds of the peer's, so the game sends it again and
// again and a lost one costs nothing. The checksums travel on the reliable lane. Each run has a
// number (the battle of a series) and inputs of another run are ignored.
class Lockstep {
public:
  static constexpr std::size_t MaxInputsPerMessage = LockstepMaxInputsPerMessage;

  Lockstep(std::size_t localSide, std::uint32_t inputDelay, std::uint32_t run = 0);

  // Whether the local input of one more tick may be given now: no more than the delay ahead of the
  // tick to play.
  [[nodiscard]] bool wantsInput() const { return inputs_.wantsInput(tick_); }
  // The local input of the next tick it is due for.
  void submit(std::uint32_t input) { inputs_.submit(input); }
  // The inputs message for the unreliable lane (see above).
  [[nodiscard]] Bytes inputs() const { return inputs_.message(); }
  // Whether some local input has not been acknowledged by the peer yet.
  [[nodiscard]] bool unacknowledged() const { return inputs_.unacknowledged(); }
  // A message of the peer: false when it is not a lockstep message (another protocol's), an error
  // when it is one and is damaged. Inputs of another run are taken as read and ignored.
  core::Result<bool> receive(std::span<const std::uint8_t> message);
  // The two inputs of the tick to play, by side, once both are known.
  [[nodiscard]] std::optional<std::array<std::uint32_t, 2>> ready() const;
  // The tick to play was played and left the state with `checksum`; the message tells the peer,
  // on the reliable lane.
  Bytes played(std::uint64_t checksum);

  [[nodiscard]] std::uint32_t tick() const { return tick_; }
  [[nodiscard]] std::uint32_t run() const { return inputs_.run(); }
  [[nodiscard]] std::uint32_t inputDelay() const { return inputs_.delay(); }
  [[nodiscard]] std::size_t localSide() const { return inputs_.localSide(); }
  // The first tick whose checksums differed.
  [[nodiscard]] const std::optional<std::uint32_t>& desyncAt() const {
    return checksums_.desyncAt();
  }
  // Ticks played whose peer checksum has not arrived yet.
  [[nodiscard]] std::size_t uncheckedTicks() const { return checksums_.unchecked(); }

private:
  std::uint32_t tick_ = 0;
  LockstepInputs inputs_;
  LockstepChecksums checksums_;
};

} // namespace dwe::net
