#pragma once

#include <NameKeys.hpp>
#include <ScreenSettings.hpp>
#include <Traits.hpp>

#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace dwe::screens {

// The partner menu's traits page (apps/docs/architecture/rulesets.md, «Traits»): shown only when
// the ruleset has traits; one entry per trait in force, its name and description from the text
// keys trait_names.<id> and trait_descs.<id>, and the form it comes from.
inline constexpr std::string_view PartnerTraitsOnSetting = "partner.traits.on";
inline constexpr std::string_view PartnerTraitList = "partner.trait";

struct TraitView {
  std::string id;
  std::string nameKey;
  std::string descriptionKey;
  std::string speciesKey;

  friend bool operator==(const TraitView&, const TraitView&) = default;
};

struct PartnerTraitsView {
  bool on = false;
  std::vector<TraitView> traits;
};

[[nodiscard]] PartnerTraitsView
partnerTraitsViewOf(bool on, std::span<const ruleset::TraitInForce> held, const NameKeys& names);

void addTraitSettings(ScreenSettings& settings, const PartnerTraitsView& view);

} // namespace dwe::screens
