#pragma once

#include <CoreError.hpp>
#include <PartnerEvents.hpp>
#include <PoopCareCleanup.hpp>
#include <PoopCareGifts.hpp>
#include <PoopCareRewards.hpp>
#include <PoopCareSave.hpp>
#include <PoopCareTypes.hpp>
#include <Ruleset.hpp>
#include <SessionSystem.hpp>

#include <string_view>
#include <utility>

namespace dwe::session {

// The poop cleanup and the carer score (game::carer; the option poop_cleanup, on by default): the
// `poop_care` rules and save section. Off, or without the rules, it does nothing at all, so the
// game is the original's. Its draws use their own seeded sequence, never the session's.
class PoopCareAdapter final : public SessionSystem {
public:
  static constexpr std::string_view SaveName = PoopCareSaveName;

  explicit PoopCareAdapter(PoopCareDesc desc);

  [[nodiscard]] ruleset::SectionChecks sectionChecks() const override;
  core::Result<void> readRules(const ruleset::Ruleset& rules) override;
  core::Result<void> addSaveSections(game::save::SaveSections& sections) override;
  core::Result<void> startNewGame(GameSession& session) override;
  void tick(GameSession& session, const ruleset::ClockAdvance& advance) override;
  void routePartnerEvent(GameSession& session, const game::partner::PartnerEvent& event) override;
  void afterLoad(GameSession& session) override;

  void setEnabled(bool enabled) { setup_.enabled = enabled; }
  // Whether the improvement runs: the option is on and the ruleset has its rules.
  [[nodiscard]] bool active() const { return setup_.active(); }
  [[nodiscard]] const game::carer::CarerRules* rules() const {
    return setup_.rules ? &*setup_.rules : nullptr;
  }
  [[nodiscard]] const game::carer::CarerRecord& record() const { return save_.record(); }

  // The kit, the gifts and the album's cards.
  template <class Self>
  [[nodiscard]] auto& gifts(this Self& self) {
    return std::forward_like<Self&>(self.gifts_);
  }
  // The notices for the player and the prizes.
  template <class Self>
  [[nodiscard]] auto& rewards(this Self& self) {
    return std::forward_like<Self&>(self.rewards_);
  }
  // The piles noted, scooped and thrown away, and the residents met.
  template <class Self>
  [[nodiscard]] auto& cleanup(this Self& self) {
    return std::forward_like<Self&>(self.cleanup_);
  }

private:
  PoopCareSetup setup_;
  PoopCareSave save_;
  PoopCareGifts gifts_;
  PoopCareRewards rewards_;
  PoopCareCleanup cleanup_;
};

} // namespace dwe::session
