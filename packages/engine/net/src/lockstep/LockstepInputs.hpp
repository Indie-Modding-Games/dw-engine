#pragma once

#include <CoreError.hpp>
#include <NetDatagram.hpp>
#include <NetWire.hpp>

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <vector>

#include "lockstep/LockstepMessages.hpp"

namespace dwe::net {

// The inputs of a lockstep run: this side's, scheduled `delay` ticks ahead, and the peer's, with
// what each side has acknowledged of the other's.
class LockstepInputs {
public:
  LockstepInputs(std::size_t localSide, std::uint32_t delay, std::uint32_t run);

  [[nodiscard]] bool wantsInput(std::uint32_t tick) const { return scheduled_ <= tick + delay_; }
  void submit(std::uint32_t input);
  [[nodiscard]] Bytes message() const;
  [[nodiscard]] bool unacknowledged() const { return peerHas_ < scheduled_; }
  // Reads an inputs message (its kind byte already read) played at `tick`; those of another run are
  // ignored.
  core::Result<void> receive(WireReader& in, std::uint32_t tick);
  [[nodiscard]] std::optional<std::array<std::uint32_t, 2>> ready(std::uint32_t tick) const;
  // The tick was played: the peer's input for it goes, and so do local ones both sides hold.
  void played(std::uint32_t tick);

  [[nodiscard]] std::uint32_t run() const { return run_; }
  [[nodiscard]] std::uint32_t delay() const { return delay_; }
  [[nodiscard]] std::size_t localSide() const { return local_; }

private:
  void takePeerInputs(std::uint32_t first, const std::vector<std::uint32_t>& values);
  void forgetLocal(std::uint32_t tick);

  std::size_t local_;
  std::uint32_t delay_;
  std::uint32_t run_;
  std::uint32_t scheduled_;
  // The first local tick the peer does not hold, and the first of the peer's this side lacks.
  std::uint32_t peerHas_;
  std::uint32_t remoteNext_;
  std::array<std::map<std::uint32_t, std::uint32_t>, 2> inputs_;
};

} // namespace dwe::net
