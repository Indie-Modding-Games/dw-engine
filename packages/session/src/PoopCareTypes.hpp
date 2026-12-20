#pragma once

#include <Carer.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace dwe::session {

class CardsAdapter;
class EvolutionAdapter;
class InventoryAdapter;
class ItemKeeper;
class PlayerToolsAdapter;
class PoopAdapter;
class StoryAdapter;

struct PoopCareDesc {
  // All of them must outlive the adapter; one left null only takes away what it gives (no keeper:
  // a prize that does not fit the bag is lost; no cards: card gifts become the next kind).
  InventoryAdapter* inventory = nullptr;
  ItemKeeper* keeper = nullptr;
  CardsAdapter* cards = nullptr;
  EvolutionAdapter* evolution = nullptr;
  StoryAdapter* story = nullptr;
  PoopAdapter* poop = nullptr;
  // The tool box the kit is held in; without it the kit is a bag item.
  PlayerToolsAdapter* tools = nullptr;
};

// What the player should be told: points won or lost, a level reached with its prize, an
// achievement, a streak's prize, the kit handed over, a resident's praise.
struct CareNotice {
  enum class Kind : std::uint8_t {
    Points,
    Level,
    Achievement,
    PartnerAchievement,
    Streak,
    Kit,
    Praise
  };
  Kind kind = Kind::Points;
  // The points won or lost; a streak's days.
  std::int32_t points = 0;
  // The level's or the achievement's id, the streak's days, the kit's item.
  std::string id{};
  std::vector<game::carer::Given> given{};
  // The bits a prize paid the player.
  std::int32_t bits = 0;
  // A praise: the resident's species number and its line's variant.
  std::int32_t speaker = 0;
  std::int32_t variant = 0;
  // A thing given went to the item keeper (the bag had no room), or was lost.
  bool kept = false;
};

enum class ScoopResult : std::uint8_t { Off, NoKit, NoPile, BagFull, Scooped };
enum class ThrowResult : std::uint8_t { Off, Empty, Thrown };

// What the parts of the poop cleanup share: the adapters it works with, the `poop_care` rules, the
// care rules' happiness limit and the option. The adapter owns it.
struct PoopCareSetup {
  PoopCareDesc desc;
  std::optional<game::carer::CarerRules> rules;
  std::int32_t happinessMax = 0;
  bool enabled = true;

  // Whether the improvement runs: the option is on and the ruleset has its rules.
  [[nodiscard]] bool active() const { return enabled && rules.has_value(); }
};

} // namespace dwe::session
