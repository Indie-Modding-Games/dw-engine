#pragma once

#include <CoreError.hpp>
#include <PartnerCore.hpp>

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::game::partner {

// Which species the partner is and the line of forms it came through: a new game, a loaded one,
// an evolution and a rebirth, and the installed form that stands in for a missing species (D11).
class PartnerLineage {
public:
  explicit PartnerLineage(PartnerCore& core) : core_(&core) {}

  // Starts a new game with a species and its stats (initializePartner).
  core::Result<void> start(std::string_view species, const PartnerStats& stats,
                           const ruleset::GameClock& clock);
  // Takes a loaded state. A species that is not installed any more is played by the last
  // installed form of its line, or by `lastResort` (the new game's partner) when no form of it is,
  // and the save keeps the original.
  core::Result<void> restore(PartnerState state, std::string_view lastResort = {});
  // The partner evolved into another species: its care starts again (evl.c:
  // initializeEvolvedPartner). The evolution system sets the stats and the counters it owns.
  core::Result<void> changeSpecies(std::string_view species, const ruleset::GameClock& clock);
  // After the death: the partner hatches from an egg as its baby, with the egg's stats
  // (evolution.c: reincarnatePartner, initializeReincarnatedPartner). A natural death passes on a
  // part of the stats, as much as the tamer's level. `egg` is the egg box's, by its place in
  // eggs(); it counts only while the partner has lives left (dooa.c: DOOA_getSequenceState), and
  // without it the rebirth strategy picks.
  core::Result<void> rebirth(const ruleset::GameClock& clock, std::int32_t tamerLevel,
                             std::optional<std::size_t> egg = std::nullopt);
  // The eggs the partner can be reborn from, in the egg box's order.
  [[nodiscard]] const std::vector<RebirthEgg>& eggs() const { return core_->table->eggs(); }
  // The state to save: the one restored when the partner is standing in for a missing species.
  [[nodiscard]] PartnerState savedState() const;
  // Every form each life reached, oldest life first; the last one is the current life.
  [[nodiscard]] const std::vector<std::vector<std::string>>& lives() const {
    return core_->state.lineage;
  }
  // Whether this partner, in any of its lives, was ever `species`.
  [[nodiscard]] bool hasEverBeen(std::string_view species) const;
  // The forms of the current life still in force, oldest first: going back to an earlier form
  // leaves the ones reached after it.
  [[nodiscard]] std::vector<std::string> formsInForce() const;
  // Works out the traits in force again (the lineage, the species and its level).
  void refreshTraits();

private:
  [[nodiscard]] core::Result<const SpeciesCare*> findSpecies(std::string_view species) const;
  [[nodiscard]] std::optional<PartnerStandIn> standInFor(PartnerState& state,
                                                         std::string_view lastResort) const;
  [[nodiscard]] std::size_t eggIndex(std::optional<std::size_t> egg);
  // partner_impl.c: setReincarnateStats. Only a natural death passes stats on.
  [[nodiscard]] StatBlock inheritedStats(std::int32_t tamerLevel) const;

  PartnerCore* core_;
};

} // namespace dwe::game::partner
