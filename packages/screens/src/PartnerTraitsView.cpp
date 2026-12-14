#include <PartnerTraitsView.hpp>

#include <cstddef>

namespace dwe::screens {

PartnerTraitsView partnerTraitsViewOf(bool on, std::span<const ruleset::TraitInForce> held,
                                      const NameKeys& names) {
  PartnerTraitsView view{.on = on, .traits = {}};
  if (!on) {
    return view;
  }
  for (const ruleset::TraitInForce& trait : held) {
    view.traits.push_back({.id = trait.trait.id,
                           .nameKey = "trait_names." + trait.trait.id,
                           .descriptionKey = "trait_descs." + trait.trait.id,
                           .speciesKey = names.species(trait.species)});
  }
  return view;
}

void addTraitSettings(ScreenSettings& settings, const PartnerTraitsView& view) {
  settings.push_back({.name = std::string{PartnerTraitsOnSetting}, .value = view.on});
  settings.push_back(
      {.name = listCountName(PartnerTraitList), .value = static_cast<double>(view.traits.size())});
  for (std::size_t index = 0; index < view.traits.size(); ++index) {
    const TraitView& trait = view.traits[index];
    settings.push_back({.name = listEntryName(PartnerTraitList, index, "id"), .value = trait.id});
    settings.push_back(
        {.name = listEntryName(PartnerTraitList, index, "name"), .value = trait.nameKey});
    settings.push_back({.name = listEntryName(PartnerTraitList, index, "description"),
                        .value = trait.descriptionKey});
    settings.push_back(
        {.name = listEntryName(PartnerTraitList, index, "species"), .value = trait.speciesKey});
  }
}

} // namespace dwe::screens
