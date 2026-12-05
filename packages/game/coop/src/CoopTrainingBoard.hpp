#pragma once

#include <CoopProtocol.hpp>

#include <utility>

namespace dwe::game::coop {

// The host's table of every player's training, and whether it changed since everyone last heard
// it.
class TrainingBoard {
public:
  [[nodiscard]] const TrainingTable& table() const { return table_; }
  [[nodiscard]] const TrainingSeat& seat(PlayerId player) const { return table_.seats.at(player); }
  // Whether the table changed since the last take; the host then tells everyone.
  [[nodiscard]] bool takeChanged() { return std::exchange(changed_, false); }

protected:
  [[nodiscard]] TrainingTable& board() { return table_; }
  [[nodiscard]] TrainingSeat& seatOf(PlayerId player) { return table_.seats.at(player); }
  // The table changed: a new revision for everyone.
  void touch() {
    changed_ = true;
    ++table_.revision;
  }

private:
  TrainingTable table_;
  bool changed_ = true;
};

} // namespace dwe::game::coop
