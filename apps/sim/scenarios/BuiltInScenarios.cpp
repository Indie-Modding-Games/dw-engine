#include <CoreLog.hpp>
#include <SimScenario.hpp>

#include <utility>

namespace dwe::sim {

ScenarioRegistry builtInScenarios() {
  ScenarioRegistry registry;
  for (ScenarioInfo info : {battleScenario(), careScenario(), clockScenario(), raisingsScenario(),
                            rulesetDiffScenario()}) {
    if (auto added = registry.add(std::move(info)); !added) {
      core::logError("{}", added.error().message);
    }
  }
  return registry;
}

} // namespace dwe::sim
