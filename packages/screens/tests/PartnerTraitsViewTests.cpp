#include <PartnerTraitsView.hpp>

#include <doctest/doctest.h>

#include <string>
#include <vector>

using dwe::screens::addTraitSettings;
using dwe::screens::NameKeys;
using dwe::screens::partnerTraitsViewOf;
using dwe::screens::ScreenSetting;
using dwe::screens::ScreenSettings;

namespace {

std::vector<dwe::ruleset::TraitInForce> held() {
  return {{.trait = {.id = "sturdy", .untilLevel = {}, .effects = {}}, .species = "rookie_a"},
          {.trait = {.id = "quick_eater", .untilLevel = 3, .effects = {}}, .species = "baby_a"}};
}

const ScreenSetting* traitSetting(const ScreenSettings& settings, const std::string& name) {
  for (const ScreenSetting& setting : settings) {
    if (setting.name == name) {
      return &setting;
    }
  }
  return nullptr;
}

} // namespace

TEST_CASE("traits page: each trait in force with its text keys, in order") {
  const NameKeys names{nullptr, nullptr, nullptr};
  const auto traits = held();
  const auto view = partnerTraitsViewOf(true, traits, names);
  REQUIRE(view.traits.size() == 2);
  CHECK(view.traits[0].nameKey == "trait_names.sturdy");
  CHECK(view.traits[1].descriptionKey == "trait_descs.quick_eater");

  ScreenSettings settings;
  addTraitSettings(settings, view);
  REQUIRE(traitSetting(settings, "partner.traits.on") != nullptr);
  CHECK(traitSetting(settings, "partner.traits.on")->value == dwe::ui::UiValue{true});
  CHECK(traitSetting(settings, "partner.trait.count")->value == dwe::ui::UiValue{2.0});
  CHECK(traitSetting(settings, "partner.trait.1.id")->value ==
        dwe::ui::UiValue{std::string{"quick_eater"}});
  CHECK(traitSetting(settings, "partner.trait.0.name")->value ==
        dwe::ui::UiValue{std::string{"trait_names.sturdy"}});
}

TEST_CASE("traits page: a ruleset without traits hides the page and lists none") {
  const NameKeys names{nullptr, nullptr, nullptr};
  const auto traits = held();
  const auto view = partnerTraitsViewOf(false, traits, names);
  CHECK(view.traits.empty());
  ScreenSettings settings;
  addTraitSettings(settings, view);
  CHECK(traitSetting(settings, "partner.traits.on")->value == dwe::ui::UiValue{false});
  CHECK(traitSetting(settings, "partner.trait.count")->value == dwe::ui::UiValue{0.0});
}
