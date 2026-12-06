#pragma once

#include <CoopProtocol.hpp>

#include <algorithm>
#include <cstdint>
#include <limits>

namespace dwe::game::coop {

// What a player's game tells the host of its training: its session, phase, partner's lead and
// sleep, sent again every so often until the host's table shows it.
class TrainingWord {
public:
  [[nodiscard]] TrainingPhase phase() const { return word_.phase; }
  [[nodiscard]] std::uint32_t session() const { return word_.session; }
  [[nodiscard]] std::int32_t lead() const { return word_.leadMinutes; }
  void setLead(std::int32_t minutes) { word_.leadMinutes = std::max(minutes, 0); }
  void setAsleep(bool asleep) { word_.asleep = asleep; }

protected:
  explicit TrainingWord(PlayerId self) { word_.player = self; }
  [[nodiscard]] const TrainingReport& word() const { return word_; }
  void enter(TrainingPhase phase) { word_.phase = phase; }
  void setSession(std::uint32_t session) { word_.session = session; }
  // Whether the host's seat of this player shows this word.
  [[nodiscard]] bool acknowledged(const TrainingSeat& seat) const;
  // The word goes on the next send, whenever the last one went.
  void resendNow() { sentAt_ = -std::numeric_limits<double>::infinity(); }
  [[nodiscard]] bool due(double now, double every) const { return now - sentAt_ >= every; }
  void sent(double now) { sentAt_ = now; }

private:
  TrainingReport word_;
  double sentAt_ = -1.0e9;
};

} // namespace dwe::game::coop
