#include <CollectionsCup.hpp>

#include <algorithm>

namespace dwe::game::collections {

namespace {

template <typename Value, typename Wanted>
bool listAdmits(const std::vector<Value>& list, const Wanted& value) {
  return list.empty() || std::ranges::find(list, value) != list.end();
}

} // namespace

bool admits(const CupEntryRules& rules, const CupEntrant& entrant) {
  const bool specialty = rules.specialties.empty() ||
                         (entrant.specialty && listAdmits(rules.specialties, *entrant.specialty));
  return specialty && listAdmits(rules.stages, entrant.stage) &&
         listAdmits(rules.attributes, entrant.attribute) &&
         listAdmits(rules.species, std::string{entrant.species});
}

} // namespace dwe::game::collections
