#pragma once

#include <CoopProtocol.hpp>

#include <cstdint>

namespace dwe::game::coop {

// A player's game's ask for a course, as the host answered it: waiting, go on a spot, or refused
// (why, and the minutes to wait).
class TrainingGate {
public:
  enum class Gate : std::uint8_t { None, Waiting, Go, Refused };

  [[nodiscard]] Gate gate() const { return gate_; }
  [[nodiscard]] std::uint8_t spot() const { return spot_; }
  [[nodiscard]] TrainingRefusal refusal() const { return refusal_; }
  [[nodiscard]] std::int32_t waitMinutes() const { return waitMinutes_; }
  // The game took the answer: Go starts the course, Refused ends the ask.
  void taken() { gate_ = Gate::None; }

protected:
  void waitForAnswer() {
    gate_ = Gate::Waiting;
    refusal_ = TrainingRefusal::None;
    waitMinutes_ = 0;
  }
  void go(std::uint8_t spot) {
    gate_ = Gate::Go;
    spot_ = spot;
  }
  void refuse(TrainingRefusal refusal, std::int32_t waitMinutes) {
    gate_ = Gate::Refused;
    refusal_ = refusal;
    waitMinutes_ = waitMinutes;
  }

private:
  Gate gate_ = Gate::None;
  std::uint8_t spot_ = 0;
  TrainingRefusal refusal_ = TrainingRefusal::None;
  std::int32_t waitMinutes_ = 0;
};

} // namespace dwe::game::coop
