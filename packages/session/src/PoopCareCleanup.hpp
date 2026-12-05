#pragma once

#include <PoopCareTypes.hpp>
#include <PoopPiles.hpp>

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::session {

class GameSession;
class PoopCareGifts;
class PoopCareRewards;
class PoopCareSave;

// The cleanup itself: the partner's piles noted where they fall, scooped into the bag and thrown
// into bins, the piles left at the day's end and the residents met on the field. What each one
// scores goes to the rewards.
class PoopCareCleanup {
public:
  PoopCareCleanup(const PoopCareSetup& setup, PoopCareSave& save, const PoopCareGifts& gifts,
                  PoopCareRewards& rewards)
      : setup_(&setup), save_(&save), gifts_(&gifts), rewards_(&rewards) {}

  // In co-op the piles not left by this player's partner are another player's.
  void setCoop(bool coop) { coop_ = coop; }
  // The ids of the File City bins, for Ciudad limpia.
  void setCityBins(std::vector<std::string> bins) { cityBins_ = std::move(bins); }
  [[nodiscard]] std::int32_t capacity() const;

  // The partner's pile just placed on the ground.
  void noteDropped(GameSession& session, std::string_view map, game::partner::Tile tile);
  // Whether a pile lies on the tile and the player may scoop it now.
  [[nodiscard]] bool scoopable(std::string_view map, game::partner::Tile tile) const;
  // Scoops a pile; `takeFromGround` false when the co-op host already took it off.
  ScoopResult scoop(GameSession& session, std::string_view map, game::partner::Tile tile,
                    bool takeFromGround = true);
  ThrowResult throwAway(GameSession& session, std::string_view bin);
  // A recruited resident of File City met on the field.
  void meetResident(GameSession& session, std::int32_t species);
  // A day ended: the piles still on the ground cost points.
  void endDay(GameSession& session);

private:
  const PoopCareSetup* setup_;
  PoopCareSave* save_;
  const PoopCareGifts* gifts_;
  PoopCareRewards* rewards_;
  bool coop_ = false;
  std::vector<std::string> cityBins_;
};

} // namespace dwe::session
