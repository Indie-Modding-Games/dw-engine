#pragma once

namespace dwe::input::touch {

struct ReportChordStep {
  // The presses that stand alone: the game's own Select / Start presses.
  bool select = false;
  bool start = false;
  // Both have been held for HoldSeconds (once per hold).
  bool report = false;
  // Both are down now.
  bool holding = false;
};

} // namespace dwe::input::touch
