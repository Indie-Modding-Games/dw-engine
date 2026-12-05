#pragma once

#include <CoopProtocol.hpp>

#include <optional>
#include <utility>

namespace dwe::game::coop {

// A player's ask to another (a trade, a duel) until the host takes it: whom it asked, and whether
// the player called it off meanwhile (then what the host opens for it is cancelled at once).
class PendingAsk {
public:
  [[nodiscard]] std::optional<PlayerId> whom() const { return with_; }
  void start(PlayerId with) {
    with_ = with;
    cancelled_ = false;
  }
  void callOff() { cancelled_ = true; }
  // The host took it: whom no longer waits.
  void taken() { with_.reset(); }
  // Once: whether the player called it off before the host took it.
  [[nodiscard]] bool takeCancel() { return std::exchange(cancelled_, false); }
  void clear() {
    with_.reset();
    cancelled_ = false;
  }

private:
  std::optional<PlayerId> with_;
  bool cancelled_ = false;
};

} // namespace dwe::game::coop
