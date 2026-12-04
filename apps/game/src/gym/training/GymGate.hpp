#pragma once

#include <dwe/game/coop/protocol.hpp>

#include <cstdint>
#include <string_view>

namespace dwe::app {

// Co-op (#460, coop-training.md "Robust sessions"): a course asks the host for a spot of its
// machine before it starts and tells it how the course goes; the host may refuse it or end it.
class GymGate {
public:
  enum class Answer : std::uint8_t { Wait, Go, Refused };

  GymGate() = default;
  GymGate(const GymGate&) = delete;
  GymGate& operator=(const GymGate&) = delete;
  GymGate(GymGate&&) = delete;
  GymGate& operator=(GymGate&&) = delete;
  virtual ~GymGate() = default;

  virtual void want(std::string_view course) = 0;
  // Go or Refused once, then Wait again.
  [[nodiscard]] virtual Answer answer() = 0;
  [[nodiscard]] virtual std::uint8_t spot() const = 0;
  virtual void phase(game::coop::TrainingPhase phase) = 0;
  // The host ended the running course: true once.
  [[nodiscard]] virtual bool takeAbort() = 0;
};

} // namespace dwe::app
