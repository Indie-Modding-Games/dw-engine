#pragma once

#include <CoreError.hpp>
#include <NetWire.hpp>

#include <cstdint>
#include <map>
#include <optional>

namespace dwe::net {

// The state checksums of both sides of a lockstep run, compared tick by tick: the first tick they
// differ is the desync.
class LockstepChecksums {
public:
  // The tick was played here and left the state with `checksum`; the message tells the peer.
  Bytes played(std::uint32_t tick, std::uint64_t checksum);
  // Reads a checksum message (its kind byte already read).
  core::Result<void> receive(WireReader& in);

  [[nodiscard]] const std::optional<std::uint32_t>& desyncAt() const { return desync_; }
  // Ticks played whose peer checksum has not arrived yet.
  [[nodiscard]] std::size_t unchecked() const { return local_.size(); }

private:
  void compare(std::uint32_t tick);

  std::map<std::uint32_t, std::uint64_t> local_;
  std::map<std::uint32_t, std::uint64_t> remote_;
  std::optional<std::uint32_t> desync_;
};

} // namespace dwe::net
