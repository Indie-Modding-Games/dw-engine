#pragma once

#include <AssetId.hpp>
#include <CoreError.hpp>
#include <PartnerEvents.hpp>
#include <PoopPileStore.hpp>
#include <PoopPiles.hpp>
#include <Ruleset.hpp>
#include <SessionSystem.hpp>

#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

namespace dwe::session {

// The ruleset section of the piles' drawing.
inline constexpr std::string_view PoopPilesSection = "poop_piles";

// How the field draws a pile (partner_impl.c: initializePoop, renderPoop).
struct PoopPileLook {
  // The pile's model.
  assets::AssetId model;
  // A pile of this size is drawn at the model's own scale; the others in proportion.
  std::int32_t modelSize = 0;
};

// The scene of a pile on the field (partner.c: tickWildPoop): the partner runs up to the player,
// squats with one clip, leaves the pile and plays another.
struct WildPoopRules {
  std::uint32_t squatClip = 0;
  std::uint32_t afterClip = 0;
};

// The partners that eat piles find one near the player (partner_impl.c: tickPoopDetection): the
// player within `smallReach` of a pile's centre on x and on z, or `largeReach` from size
// `largeFrom` on. The partner walks to it and eats it with a clip (partner.c: partnerTickEatShit).
struct EatPoopRules {
  std::int32_t largeFrom = 0;
  std::int32_t smallReach = 0;
  std::int32_t largeReach = 0;
  std::uint32_t eatClip = 0;

  [[nodiscard]] std::int32_t reachOf(std::int32_t size) const {
    return size < largeFrom ? smallReach : largeReach;
  }
};

// The `poop_piles` rules; without `wild` a pile appears at once, without `eat` none is eaten.
struct PoopPileRules {
  PoopPileLook look;
  std::optional<WildPoopRules> wild;
  std::optional<EatPoopRules> eat;
};

// Reads the `poop_piles` section; errors name the line.
core::Result<PoopPileRules> readPoopPileRules(const ruleset::Section& section);

// The partner's poop piles around the world (partner_impl.c: WORLD_POOP), with the care rules'
// limits, and the `poop_piles` save section. The partner says it left a pile (PoopedOnGround);
// the field, which knows where the partner stands, places it. Without the `poop_piles` rules the
// piles are kept but not drawn.
class PoopAdapter final : public SessionSystem {
public:
  [[nodiscard]] ruleset::SectionChecks sectionChecks() const override;
  core::Result<void> readRules(const ruleset::Ruleset& rules) override;
  core::Result<void> addSaveSections(game::save::SaveSections& sections) override;
  core::Result<void> startNewGame(GameSession& session) override;
  void routePartnerEvent(GameSession& session, const game::partner::PartnerEvent& event) override;

  [[nodiscard]] const std::optional<PoopPileRules>& rules() const { return rules_; }

  // The piles on the ground and the ones not placed yet.
  template <class Self>
  [[nodiscard]] auto& store(this Self& self) {
    return std::forward_like<Self&>(self.store_);
  }

private:
  std::optional<PoopPileRules> rules_;
  PoopPileStore store_;
};

} // namespace dwe::session
