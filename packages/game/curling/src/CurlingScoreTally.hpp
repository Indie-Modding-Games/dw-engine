#pragma once

#include <CurlingEventLog.hpp>
#include <CurlingRink.hpp>
#include <CurlingTypes.hpp>

#include <array>
#include <cstddef>
#include <cstdint>

namespace dwe::game::curling {

// The score tally after a throw (KAR_tickScoreTally): the stones in their throw order, newest
// first, each one that newly scores blinking while its points count.
class ScoreTally {
public:
  // The stone in place `order` of the throw order (setScene).
  void record(std::size_t order, StoneRef stone) { order_.at(order) = stone; }
  // KAR_registerThrownStone: the stone just thrown joins the throw order the tally walks.
  void registerThrown(const Rink& rink, StoneRef stone);
  // Whether the tally is over; a confirm counts every stone at once.
  bool tick(const CurlingButtons& buttons, Rink& rink, EventLog& events);
  // KAR_updateRingMarkers in the tally: the ring the counted stone newly scored in, while it shows.
  [[nodiscard]] std::uint32_t litRing(const Rink& rink) const;

private:
  [[nodiscard]] Stone& at(Rink& rink, std::int32_t order) const;
  void countAll(Rink& rink);
  bool findNextScoring(Rink& rink);
  void countStone(Rink& rink, EventLog& events);
  bool blinkStone(Rink& rink);

  // KAR_D_800639C0, then MAIN_D_80135256, MAIN_D_80134A4F, MAIN_D_8013522D, MAIN_D_8013522E,
  // MAIN_D_80135230, MAIN_D_80135234.
  std::array<StoneRef, (StonesPerTeam * 2) + 1> order_{};
  std::int32_t stone_ = 0;
  std::int32_t shown_ = -1;
  bool skip_ = false;
  std::int32_t step_ = 0;
  std::int32_t blinks_ = 0;
  std::int32_t frames_ = 0;
};

} // namespace dwe::game::curling
