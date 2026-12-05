#include "reliable/ReliableReceiver.hpp"

#include <utility>

#include "reliable/ReliableLimits.hpp"

namespace dwe::net {

namespace {

// A message this far ahead of the next expected one is not kept (a peer gone wrong).
constexpr std::uint32_t Window = 4096;

} // namespace

void ReliableReceiver::accept(std::uint32_t sequence, std::span<const std::uint8_t> payload) {
  ackOwed_ = true;
  if (sequence < nextExpected_ || sequence - nextExpected_ >= Window) {
    return;
  }
  early_.try_emplace(sequence, Bytes{payload.begin(), payload.end()});
  for (auto next = early_.find(nextExpected_); next != early_.end();
       next = early_.find(nextExpected_)) {
    inbox_.push_back(std::move(next->second));
    early_.erase(next);
    ++nextExpected_;
  }
}

std::optional<Bytes> ReliableReceiver::receive() {
  if (inbox_.empty()) {
    return std::nullopt;
  }
  Bytes message = std::move(inbox_.front());
  inbox_.pop_front();
  return message;
}

std::uint32_t ReliableReceiver::mask() const {
  std::uint32_t mask = 0;
  for (std::uint32_t bit = 0; bit < ReliableMaskWidth; ++bit) {
    if (early_.contains(nextExpected_ + 1 + bit)) {
      mask |= 1U << bit;
    }
  }
  return mask;
}

} // namespace dwe::net
