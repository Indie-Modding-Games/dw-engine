#include <EvolutionExtra.hpp>
#include <EvolutionMessages.hpp>

#include <string>
#include <string_view>

namespace dwe::game::evolution {

core::Result<EvolutionExtra> EvolutionExtra::read(const ruleset::SpeciesExtra& extra,
                                                  const SpeciesCatalogue& species) {
  EvolutionExtra read;
  read.megaStep_ = extra.megaStep;
  const auto require = [&](std::string_view id) -> core::Result<Species> {
    if (const auto found = species.find(id)) {
      return *found;
    }
    return core::fail(
        messages::formatMessage(messages::UnknownForm, ruleset::SpeciesExtraSection, id));
  };
  for (const auto& [id, patch] : extra.species) {
    if (!patch.gate && !patch.yields) {
      continue;
    }
    auto target = require(id);
    if (!target) {
      return std::unexpected{target.error()};
    }
    if (patch.yields) {
      read.yielding_.insert(*target);
    }
    if (!patch.gate) {
      continue;
    }
    read.gates_.insert_or_assign(*target, *patch.gate);
  }
  if (read.megaStep_) {
    for (const std::string& id : read.megaStep_->mega) {
      auto mega = require(id);
      if (!mega) {
        return std::unexpected{mega.error()};
      }
      read.megas_.insert(*mega);
    }
  }
  return read;
}

const ruleset::SpeciesGate* EvolutionExtra::gate(Species target) const {
  const auto found = gates_.find(target);
  return found == gates_.end() ? nullptr : &found->second;
}

} // namespace dwe::game::evolution
