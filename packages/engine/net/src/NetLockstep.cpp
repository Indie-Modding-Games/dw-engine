#include <NetLockstep.hpp>

namespace dwe::net {

Lockstep::Lockstep(std::size_t localSide, std::uint32_t inputDelay, std::uint32_t run)
    : inputs_{localSide, inputDelay, run} {}

core::Result<bool> Lockstep::receive(std::span<const std::uint8_t> message) {
  if (message.empty() ||
      (message.front() != LockstepInputMessage && message.front() != LockstepChecksumMessage)) {
    return false;
  }
  WireReader in{message};
  const auto kind = in.get<std::uint8_t>();
  const core::Result<void> read =
      kind == LockstepInputMessage ? inputs_.receive(in, tick_) : checksums_.receive(in);
  if (!read) {
    return std::unexpected{read.error()};
  }
  return true;
}

std::optional<std::array<std::uint32_t, 2>> Lockstep::ready() const {
  if (checksums_.desyncAt()) {
    return std::nullopt;
  }
  return inputs_.ready(tick_);
}

Bytes Lockstep::played(std::uint64_t checksum) {
  const std::uint32_t tick = tick_++;
  inputs_.played(tick);
  return checksums_.played(tick, checksum);
}

} // namespace dwe::net
