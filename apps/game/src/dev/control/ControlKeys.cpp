#include "ControlKeys.hpp"

#include <algorithm>
#include <cstddef>

namespace dwe::app {

namespace {

void addOnce(std::vector<platform::KeyCode>& keys, platform::KeyCode code) {
  if (std::ranges::find(keys, code) == keys.end()) {
    keys.push_back(code);
  }
}

} // namespace

ControlKeys::Span ControlKeys::press(std::uint64_t now, std::uint64_t ticks,
                                     const std::vector<platform::KeyCode>& keys) {
  const std::uint64_t from = presses_.empty() ? now : std::max(now, presses_.back().span.to);
  const Span span{.from = from, .to = from + ticks};
  presses_.push_back({.span = span, .keys = keys});
  return span;
}

void ControlKeys::hold(const std::vector<platform::KeyCode>& keys,
                       const std::vector<std::string>& names) {
  for (std::size_t index = 0; index < keys.size(); ++index) {
    if (std::ranges::find(held_, keys[index]) == held_.end()) {
      held_.push_back(keys[index]);
      heldNames_.push_back(names[index]);
    }
  }
}

void ControlKeys::release(const std::vector<platform::KeyCode>& keys) {
  if (keys.empty()) {
    held_.clear();
    heldNames_.clear();
  }
  for (const platform::KeyCode code : keys) {
    if (const auto found = std::ranges::find(held_, code); found != held_.end()) {
      heldNames_.erase(heldNames_.begin() + (found - held_.begin()));
      held_.erase(found);
    }
  }
}

std::vector<platform::KeyCode> ControlKeys::wantedAt(std::uint64_t tick) const {
  std::vector<platform::KeyCode> wanted = held_;
  for (const Press& press : presses_) {
    if (press.span.from > tick || tick >= press.span.to) {
      continue;
    }
    for (const platform::KeyCode code : press.keys) {
      addOnce(wanted, code);
    }
  }
  return wanted;
}

void ControlKeys::beforeTick(std::uint64_t tick, std::vector<platform::KeyChanged>& changes) {
  while (!presses_.empty() && presses_.front().span.to <= tick) {
    presses_.pop_front();
  }
  const std::vector<platform::KeyCode> wanted = wantedAt(tick);
  for (const platform::KeyCode code : std::vector{down_}) {
    if (std::ranges::find(wanted, code) == wanted.end()) {
      changes.push_back({.key = code, .down = false, .repeat = false});
      std::erase(down_, code);
    }
  }
  for (const platform::KeyCode code : wanted) {
    if (std::ranges::find(down_, code) == down_.end()) {
      changes.push_back({.key = code, .down = true, .repeat = false});
      down_.push_back(code);
    }
  }
}

} // namespace dwe::app
