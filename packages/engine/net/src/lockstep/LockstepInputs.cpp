#include "lockstep/LockstepInputs.hpp"

#include <algorithm>
#include <format>
#include <vector>

namespace dwe::net {

namespace {

// A peer may not send inputs further ahead than this (a broken or hostile peer would fill the
// memory otherwise).
constexpr std::uint32_t MaxAhead = 600;

// The input of a side at a tick: none before the delay, and none yet when it has not arrived.
std::optional<std::uint32_t> inputAt(const std::map<std::uint32_t, std::uint32_t>& inputs,
                                     std::uint32_t delay, std::uint32_t tick) {
  if (tick < delay) {
    return 0;
  }
  const auto found = inputs.find(tick);
  if (found == inputs.end()) {
    return std::nullopt;
  }
  return found->second;
}

} // namespace

LockstepInputs::LockstepInputs(std::size_t localSide, std::uint32_t delay, std::uint32_t run)
    : local_{localSide & 1U}, delay_{delay}, run_{run}, scheduled_{delay}, peerHas_{delay},
      remoteNext_{delay} {}

void LockstepInputs::submit(std::uint32_t input) {
  inputs_.at(local_)[scheduled_++] = input;
}

Bytes LockstepInputs::message() const {
  const std::uint32_t count =
      std::min<std::uint32_t>(scheduled_ - peerHas_, LockstepMaxInputsPerMessage);
  WireWriter out;
  out.put(LockstepInputMessage)
      .put(run_)
      .put(remoteNext_)
      .put(peerHas_)
      .put(static_cast<std::uint8_t>(count));
  const auto& local = inputs_.at(local_);
  for (std::uint32_t tick = peerHas_; tick < peerHas_ + count; ++tick) {
    out.put(local.at(tick));
  }
  return out.take();
}

core::Result<void> LockstepInputs::receive(WireReader& in, std::uint32_t tick) {
  const auto run = in.get<std::uint32_t>();
  const auto acknowledged = in.get<std::uint32_t>();
  const auto first = in.get<std::uint32_t>();
  const auto count = in.get<std::uint8_t>();
  std::vector<std::uint32_t> values;
  for (std::uint8_t index = 0; index < count && in.ok(); ++index) {
    values.push_back(in.get<std::uint32_t>());
  }
  if (!in.done() || count > LockstepMaxInputsPerMessage) {
    return core::fail("a damaged lockstep inputs message");
  }
  if (run != run_) {
    return {};
  }
  if (acknowledged < delay_ || acknowledged > scheduled_ || first < delay_ ||
      first + count > tick + delay_ + MaxAhead) {
    return core::fail(std::format("a lockstep inputs message out of range (ticks {} to {})", first,
                                  first + count));
  }
  peerHas_ = std::max(peerHas_, acknowledged);
  takePeerInputs(first, values);
  forgetLocal(tick);
  return {};
}

void LockstepInputs::takePeerInputs(std::uint32_t first, const std::vector<std::uint32_t>& values) {
  auto& remote = inputs_.at(1 - local_);
  for (std::size_t index = 0; index < values.size(); ++index) {
    const auto tick = first + static_cast<std::uint32_t>(index);
    if (tick >= remoteNext_ || remote.contains(tick)) {
      remote[tick] = values[index];
    }
  }
  while (remote.contains(remoteNext_)) {
    ++remoteNext_;
  }
}

std::optional<std::array<std::uint32_t, 2>> LockstepInputs::ready(std::uint32_t tick) const {
  const std::optional<std::uint32_t> first = inputAt(inputs_.at(0), delay_, tick);
  const std::optional<std::uint32_t> second = inputAt(inputs_.at(1), delay_, tick);
  if (!first || !second) {
    return std::nullopt;
  }
  return std::array{*first, *second};
}

void LockstepInputs::played(std::uint32_t tick) {
  inputs_.at(1 - local_).erase(tick);
  forgetLocal(tick + 1);
}

void LockstepInputs::forgetLocal(std::uint32_t tick) {
  // A local input goes once it was played here and the peer holds it.
  auto& local = inputs_.at(local_);
  const std::uint32_t done = std::min(peerHas_, tick);
  local.erase(local.begin(), local.lower_bound(done));
}

} // namespace dwe::net
