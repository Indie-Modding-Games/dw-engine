#pragma once

#include <array>
#include <cstdint>
#include <format>
#include <string>

namespace dwe::app {

// Where a frame's time went, in the order the loop runs them; the slow frame's line names them.
class FramePhases {
public:
  enum Phase : std::uint8_t { Ticks, Update, Ui, Render, Count };

  void start(double now) {
    last_ = now;
    seconds_.fill(0.0);
  }
  void mark(Phase phase, double now) {
    seconds_.at(phase) = now - last_;
    last_ = now;
  }
  [[nodiscard]] double seconds(Phase phase) const { return seconds_.at(phase); }
  [[nodiscard]] std::string text() const {
    return std::format("ticks {:.1f} ms, update {:.1f} ms, ui {:.1f} ms, render {:.1f} ms",
                       seconds_.at(Ticks) * 1000.0, seconds_.at(Update) * 1000.0,
                       seconds_.at(Ui) * 1000.0, seconds_.at(Render) * 1000.0);
  }

private:
  double last_ = 0.0;
  std::array<double, Count> seconds_{};
};

} // namespace dwe::app
