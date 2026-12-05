#include "reliable/ReliableSender.hpp"

#include "reliable/ReliableLimits.hpp"

namespace dwe::net {

namespace {

// At most this many messages go again on one poll, so a long silence does not flood the link.
constexpr std::size_t ResendBurst = 64;

} // namespace

void ReliableSender::queue(std::span<const std::uint8_t> message) {
  outgoing_.emplace(nextSequence_++,
                    Outgoing{.message = Bytes{message.begin(), message.end()}, .sentAt = {}});
}

void ReliableSender::acknowledged(std::uint32_t upTo, std::uint32_t mask) {
  outgoing_.erase(outgoing_.begin(), outgoing_.upper_bound(upTo));
  for (std::uint32_t bit = 0; bit < ReliableMaskWidth; ++bit) {
    if ((mask & (1U << bit)) != 0) {
      outgoing_.erase(upTo + 2 + bit);
    }
  }
}

bool ReliableSender::transmitDue(Millis now,
                                 const std::function<void(std::uint32_t, const Bytes&)>& transmit) {
  std::size_t burst = 0;
  bool sent = false;
  for (auto& [sequence, outgoing] : outgoing_) {
    const bool fresh = !outgoing.sentAt;
    if (!fresh && now - *outgoing.sentAt < resendAfter_) {
      continue;
    }
    if (burst++ >= ResendBurst) {
      break;
    }
    if (!fresh) {
      ++resent_;
    }
    outgoing.sentAt = now;
    transmit(sequence, outgoing.message);
    sent = true;
  }
  return sent;
}

} // namespace dwe::net
