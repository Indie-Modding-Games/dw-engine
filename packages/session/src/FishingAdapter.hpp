#pragma once

#include <CoreError.hpp>
#include <Fishing.hpp>
#include <FishingRules.hpp>
#include <FishingTable.hpp>
#include <FishingTackle.hpp>
#include <SessionSystem.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::session {

class InventoryAdapter;
class StoryAdapter;

// Whether the pause menu offers fishing (main/fish.c: getFishingAvailability).
enum class FishingAvailability : std::uint8_t {
  // Not a fishing map, or fishing is off on it.
  None,
  // A fishing map, but no rod or no food to bait it with: the entry shows, greyed.
  Unready,
  Ready,
};

// The fishing of the fishing maps (main/fish.c, the FISH overlay): the `fishing` rules,
// data/fishing and the rod triggers. It owns the water of the map the player is on; the game's
// screen ticks it and hands the events back to apply(). Without the table or the rules no map has
// fishing.
class FishingAdapter final : public SessionSystem {
public:
  // The inventory and the story must outlive the adapter.
  FishingAdapter(InventoryAdapter& inventory, StoryAdapter& story,
                 std::optional<assets::FishingTable> table);

  [[nodiscard]] ruleset::SectionChecks sectionChecks() const override;
  core::Result<void> readRules(const ruleset::Ruleset& rules) override;
  // Keeps the line's strength up with the player level perks (the boosts' lineBonus).
  void tick(GameSession& session, const ruleset::ClockAdvance& advance) override;
  // What helps the rod next time it comes out (Fishing::start): the line's strength from the perks,
  // the bites from the weather (WeatherFishing).
  template <class Self>
  [[nodiscard]] auto& boosts(this Self& self) {
    return std::forward_like<Self&>(self.boosts_);
  }

  template <class Self>
  [[nodiscard]] auto& tackle(this Self& self) {
    return std::forward_like<Self&>(self.tackle_);
  }

  // The player entered a map (checkFishingMap): a fishing map gets its water, any other none.
  void enterMap(std::string_view mapId);
  // The water of the current map, or nullptr off a fishing map.
  template <class Self>
  [[nodiscard]] auto* fishing(this Self& self) {
    return self.fishing_ ? &*self.fishing_ : nullptr;
  }
  // The data of the current map's fishing (its image and scale), or nullptr off a fishing map.
  [[nodiscard]] const assets::FishingMapEntry* map() const { return fishing_ ? map_ : nullptr; }

  [[nodiscard]] FishingAvailability availability() const;
  // main/fish.c: deinitializeFishing: the partner's natural death (partnerTickDying) takes the
  // water of the map away, fish, sea serpent, ripples and marks, until a map loads again
  // (enterMap). Measured on mayo06: FISHING_DATA_PTR is NULL from the first dying frame and the
  // serpent's lines leave the lake.
  void leaveWater();
  // main/fish.c: setFishingDisabled and setFishingEnabled: the partner's evolution and death scenes
  // stop the fishing of the map while they run and give it back at their end; nothing off a
  // fishing map.
  void setFishingDisabled();
  void setFishingEnabled();

  // Applies a tick's events: an eaten bait leaves the bag, a catch goes in it (FISH_tickRod), a
  // landed fish counts for the partner and the records, and the sea serpent stops fishing on the
  // map (tamerTickFishing). The catches come back for the screen's messages.
  std::vector<FishingCatch> apply(GameSession& session, const game::fishing::FishingOutput& out);

  // The longest fish of a kind landed this run (FISH_RECORD_SIZE, which is not saved).
  [[nodiscard]] std::int32_t record(std::int32_t fishKind) const;
  // The sound slot of the fishing's sounds (FishingEventKind::Sound).
  [[nodiscard]] std::int32_t soundSlot() const { return rules_ ? rules_->sounds.slot : 0; }

private:
  FishingTackle tackle_;
  std::optional<assets::FishingTable> table_;
  std::optional<game::fishing::FishingRules> rules_;
  std::optional<game::fishing::Fishing> fishing_;
  const assets::FishingMapEntry* map_ = nullptr;
  game::fishing::FishingBoosts boosts_;
  std::array<std::int32_t, 8> records_{};
};

} // namespace dwe::session
