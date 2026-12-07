#pragma once

#include <EvolutionInputs.hpp>
#include <EvolutionMega.hpp>
#include <EvolutionReport.hpp>
#include <EvolutionStrategies.hpp>
#include <EvolutionTables.hpp>

#include <functional>
#include <memory>
#include <optional>
#include <utility>

namespace dwe::game::evolution {

// The natural evolution's choice: the target the section's selection and scoring pick, and the
// form a randomized run's natural map gives for it.
class NaturalTargets {
public:
  // The form a natural evolution from a species into a chart target gives instead (a randomized
  // run): the target's requirements still decide, the given form's stats are what it gets.
  using Map = std::function<Species(Species from, Species target)>;

  NaturalTargets(std::unique_ptr<EvolutionSelection> selection,
                 std::unique_ptr<RequirementScoring> scoring)
      : selection_(std::move(selection)), scoring_(std::move(scoring)) {}

  void setMap(Map map) { map_ = std::move(map); }

  // The target the selection picks for the query; nothing when none passes.
  [[nodiscard]] std::optional<Species> select(const EvolutionQuery& query) const {
    return selection_->select(query, *scoring_);
  }

  // How the query's partner stands toward a target, as the scoring counts it.
  [[nodiscard]] std::optional<RequirementReport> report(const EvolutionQuery& query,
                                                        Species target) const {
    return scoring_->report(query, target);
  }

  // The target through the map; Megas keep their forms, and an empty map plays the chart as it is.
  [[nodiscard]] Species mapped(const EvolutionTables& tables, Species from, Species target) const {
    if (!map_ || isMega(tables, target)) {
      return target;
    }
    return map_(from, target);
  }

private:
  std::unique_ptr<EvolutionSelection> selection_;
  std::unique_ptr<RequirementScoring> scoring_;
  Map map_;
};

} // namespace dwe::game::evolution
