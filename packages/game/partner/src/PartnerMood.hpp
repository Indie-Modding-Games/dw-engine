#pragma once

#include <CareFrame.hpp>
#include <PartnerCore.hpp>

#include <cstdint>

namespace dwe::game::partner {

// Happiness, discipline and tiredness: praise and scolds, sulking, how the map feels, and what the
// care counts against the tamer (partner_impl.c: handlePraiseScold, tickTirednessMechanics,
// tickUnhappinessMechanics).
class PartnerMood {
public:
  explicit PartnerMood(PartnerCore& core) : core_(&core) {}

  void scold();
  void praise();
  // The partner entered a map: the area effects count from 0 (setupPartnerOnWarp).
  void enterMap();

  // tamer.c: addTamerLevel. The session keeps the level and its limits.
  void rollTamerLevel(std::int32_t percent, std::int32_t amount);
  void countCareMistake(CareMistakeCause cause);

  void tickTiredness(const FrameTime& time, const CareContext& context);
  void tickSulking(const FrameTime& time);
  void tickTimers();

private:
  void loseStatsToSulking();

  PartnerCore* core_;
};

} // namespace dwe::game::partner
