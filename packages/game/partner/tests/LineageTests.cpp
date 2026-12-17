#include <CoreYaml.hpp>
#include <PartnerStateYaml.hpp>

#include <doctest/doctest.h>

#include <ostream>
#include <string>
#include <vector>

#include "partner_fixture.hpp"

namespace dwe::game::partner {

namespace {

using testing::OriginalRuleset;
using testing::Raising;
using Forms = std::vector<std::string>;

void lineageEvolve(Raising& raising, std::string_view species) {
  REQUIRE(raising.partner().lineage().changeSpecies(species, raising.clock()).has_value());
}

void dieAndHatch(Raising& raising) {
  testing::dieNaturally(raising);
  REQUIRE(raising.partner().lineage().rebirth(raising.clock(), 0).has_value());
}

} // namespace

TEST_CASE("lineage: each life keeps the forms it reached, and a rebirth opens a new one") {
  OriginalRuleset original;
  Raising raising(original.rules(), "koro");
  raising.quiet();
  lineageEvolve(raising, "agu");
  lineageEvolve(raising, "greymon");
  CHECK(raising.partner().lineage().lives() == std::vector<Forms>{{"koro", "agu", "greymon"}});
  dieAndHatch(raising);
  const std::string baby = raising.state().species;
  CHECK(raising.partner().lineage().lives() ==
        std::vector<Forms>{{"koro", "agu", "greymon"}, {baby}});
  CHECK(raising.partner().lineage().formsInForce() == Forms{baby});
  CHECK(raising.partner().lineage().hasEverBeen("greymon"));
  CHECK(raising.partner().lineage().hasEverBeen(baby));
  CHECK_FALSE(raising.partner().lineage().hasEverBeen("nobody"));
}

TEST_CASE("lineage: going back a form leaves the forms reached after it in force") {
  OriginalRuleset original;
  Raising raising(original.rules(), "koro");
  lineageEvolve(raising, "agu");
  lineageEvolve(raising, "greymon");
  CHECK(raising.partner().lineage().formsInForce() == Forms{"koro", "agu", "greymon"});
  lineageEvolve(raising, "agu");
  CHECK(raising.partner().lineage().formsInForce() == Forms{"koro", "agu"});
  CHECK(raising.partner().lineage().lives().back() == Forms{"koro", "agu", "greymon", "agu"});
  CHECK(raising.partner().lineage().hasEverBeen("greymon"));
}

TEST_CASE("lineage: a save keeps every life, and one from before the lineage loads with none") {
  OriginalRuleset original;
  Raising raising(original.rules(), "koro");
  raising.quiet();
  lineageEvolve(raising, "agu");
  dieAndHatch(raising);
  const PartnerState saved = raising.partner().lineage().savedState();
  const core::YamlNode node = toYaml(saved);
  REQUIRE(node.find("lineage") != nullptr);
  const auto restored = fromYaml(node);
  REQUIRE_MESSAGE(restored.has_value(), testing::errorOf(restored));
  CHECK(restored->lineage == saved.lineage);

  PartnerState before = saved;
  before.lineage.clear();
  const core::YamlNode old = toYaml(before);
  REQUIRE(old.find("lineage") == nullptr);
  const auto loaded = fromYaml(old);
  REQUIRE_MESSAGE(loaded.has_value(), testing::errorOf(loaded));
  CHECK(loaded->lineage.empty());

  Raising resumed(original.rules(), "agu");
  REQUIRE(resumed.partner().lineage().restore(*loaded).has_value());
  CHECK(resumed.partner().lineage().lives().empty());
  CHECK(resumed.partner().lineage().formsInForce() == Forms{loaded->species});
  lineageEvolve(resumed, "greymon");
  CHECK(resumed.partner().lineage().lives() == std::vector<Forms>{{loaded->species, "greymon"}});
}

} // namespace dwe::game::partner
