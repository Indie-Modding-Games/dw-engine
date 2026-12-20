#pragma once

#include <Carer.hpp>
#include <PoopCareTypes.hpp>

#include <cstdint>
#include <utility>
#include <vector>

namespace dwe::session {

class GameSession;
class PoopCareGifts;
class PoopCareSave;

// What the score's changes bring: the notices for the player, the levels' and streaks' prizes with
// their happiness, the bag and scoop handed over and a resident's praise.
class PoopCareRewards {
public:
  PoopCareRewards(const PoopCareSetup& setup, PoopCareSave& save, PoopCareGifts& gifts)
      : setup_(&setup), save_(&save), gifts_(&gifts) {}

  // Tells an outcome's points and achievements and gives the levels and the streak it reached.
  void apply(GameSession& session, const game::carer::Outcome& outcome);
  // The debug command's points (carer_points): added to the score, then told and claimed as a
  // scoop's are.
  void addPoints(GameSession& session, std::int32_t points);
  // Jijimon hands over the bag and scoop, unless the bag already has them.
  void giveKit();
  // Gives once the rewards of the achievements held without them (a save from before rewards).
  void rewardHeld(GameSession& session);
  // A resident praises the carer; a gift may come with it.
  void praise(std::int32_t species, const game::carer::Praise& spoken);

  [[nodiscard]] std::vector<CareNotice> takeNotices() { return std::exchange(notices_, {}); }
  void clearNotices() { notices_.clear(); }

private:
  void claim(GameSession& session);
  // An achievement's notice, with its reward given when the rules have one.
  void reward(GameSession& session, CareNotice notice);
  void pay(std::int32_t bits) const;
  void cheer(GameSession& session, std::int32_t happiness) const;

  const PoopCareSetup* setup_;
  PoopCareSave* save_;
  PoopCareGifts* gifts_;
  std::vector<CareNotice> notices_;
};

} // namespace dwe::session
