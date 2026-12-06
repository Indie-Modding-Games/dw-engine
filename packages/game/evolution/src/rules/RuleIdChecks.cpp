#include "RuleIdChecks.hpp"

#include <CoreLog.hpp>
#include <EvolutionMessages.hpp>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace dwe::game::evolution {

namespace {

// The checks that every form and item the rules name is in the tables.
class RuleIdCheck {
public:
  explicit RuleIdCheck(const EvolutionTables& tables) : tables_(&tables) {}

  void form(std::string_view id, std::string_view where) {
    if (!error_ && !tables_->find(id)) {
      error_ = core::Error{messages::formatMessage(messages::UnknownForm, where, id)};
    }
  }

  void forms(const std::vector<std::string>& ids, std::string_view where) {
    for (const std::string& id : ids) {
      form(id, where);
    }
  }

  [[nodiscard]] const std::optional<core::Error>& error() const { return error_; }

private:
  const EvolutionTables* tables_;
  std::optional<core::Error> error_;
};

} // namespace

std::optional<core::Error> checkRuleIds(const EvolutionRules& rules,
                                        const EvolutionTables& tables) {
  RuleIdCheck check{tables};
  for (const auto& [baby, target] : rules.babyTargets) {
    check.form(baby, messages::BabyTargetsWhere);
    check.form(target, messages::BabyTargetsWhere);
  }
  check.form(rules.fallback.rookieTarget, messages::FallbackWhere);
  if (!rules.fallback.babyTarget.empty()) {
    check.form(rules.fallback.babyTarget, messages::FallbackBabyWhere);
  }
  for (const auto* specials : {&rules.specials.wakeUp, &rules.specials.praiseScold}) {
    for (const SpecialRule& special : *specials) {
      check.form(special.target, messages::SpecialWhere);
      check.forms(special.from, messages::SpecialWhere);
    }
  }
  for (const auto& [item, target] : rules.items.fixed) {
    check.form(target, messages::ItemsWhere);
  }
  check.forms(rules.statGains.scaledTargets, messages::ScaledWhere);
  check.forms(rules.rebirth.babies, messages::RebirthWhere);
  return check.error();
}

// A data lint: the babies that only reach an in-training form through fallback.baby_target.
void warnBabiesWithoutTarget(const EvolutionRules& rules, const EvolutionTables& tables) {
  for (const Species species : tables.allSpecies()) {
    if (tables.levelOf(species) != Level::Baby ||
        rules.babyTargets.contains(tables.idOf(species)) ||
        std::ranges::any_of(tables.pathTargets(species), [&](Species target) {
          return tables.levelOf(target) == Level::InTraining;
        })) {
      continue;
    }
    core::logWarning("{}",
                     messages::formatMessage(messages::BabyWithoutTarget, tables.idOf(species),
                                             rules.fallback.babyTarget.empty()
                                                 ? std::string_view{"nothing"}
                                                 : std::string_view{rules.fallback.babyTarget}));
  }
}

} // namespace dwe::game::evolution
