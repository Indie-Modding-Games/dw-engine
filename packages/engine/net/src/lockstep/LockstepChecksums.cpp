#include "lockstep/LockstepChecksums.hpp"

#include <format>

#include "lockstep/LockstepMessages.hpp"

namespace dwe::net {

Bytes LockstepChecksums::played(std::uint32_t tick, std::uint64_t checksum) {
  local_[tick] = checksum;
  compare(tick);
  WireWriter out;
  out.put(LockstepChecksumMessage).put(tick).put(checksum);
  return out.take();
}

core::Result<void> LockstepChecksums::receive(WireReader& in) {
  const auto tick = in.get<std::uint32_t>();
  const auto checksum = in.get<std::uint64_t>();
  if (!in.done()) {
    return core::fail(std::format("a damaged lockstep checksum for tick {}", tick));
  }
  remote_[tick] = checksum;
  compare(tick);
  return {};
}

void LockstepChecksums::compare(std::uint32_t tick) {
  const auto local = local_.find(tick);
  const auto remote = remote_.find(tick);
  if (local == local_.end() || remote == remote_.end()) {
    return;
  }
  if (local->second != remote->second && !desync_) {
    desync_ = tick;
  }
  local_.erase(local);
  remote_.erase(remote);
}

} // namespace dwe::net
