#include <MapAmbience.hpp>
#include <StandInBasePacks.hpp>

#include <cmath>
#include <cstdint>

#include "AmbienceRig.hpp"

using namespace dwe::game::ambience;

TEST_CASE("a bed fades in when its map is entered") {
  AmbienceRig rig;
  rig.enter("wood01");
  rig.frame();
  CHECK(rig.gain("sound/day") < 0.2F);
  rig.run(1.0);
  CHECK(rig.gain("sound/day") == doctest::Approx(std::sqrt(0.5F)).epsilon(0.03));
  rig.run(1.1);
  CHECK(rig.gain("sound/day") == doctest::Approx(1.0F));
  CHECK(rig.director->loops().size() == 1);
}

TEST_CASE("a bed two maps share goes on as the same voice") {
  AmbienceRig rig;
  rig.enter("wood01");
  rig.run(3.0);
  const std::uint32_t id = rig.loop("sound/day")->id;
  rig.enter("town");
  for (int frame = 0; frame < 200; ++frame) {
    rig.frame();
    REQUIRE(rig.loop("sound/day") != nullptr);
    CHECK(rig.loop("sound/day")->id == id);
    CHECK(rig.gain("sound/day") == doctest::Approx(1.0F));
  }
}

TEST_CASE("two beds cross without a dip in the loudness") {
  AmbienceRig rig;
  rig.enter("wood01");
  rig.run(3.0);
  rig.enter("town", "bed: trees");
  rig.run(1.0);
  const float before = rig.gain("sound/day");
  const float after = rig.gain("sound/leaves");
  CHECK(before > 0.5F);
  CHECK(after > 0.5F);
  CHECK((before * before) + (after * after) == doctest::Approx(1.0F).epsilon(0.03));
  rig.run(1.5);
  CHECK(rig.loop("sound/day") == nullptr);
  CHECK(rig.gain("sound/leaves") == doctest::Approx(1.0F));
}

TEST_CASE("a map without ambience fades to silence") {
  AmbienceRig rig;
  rig.enter("wood01");
  rig.run(3.0);
  rig.enter("cellar");
  rig.run(1.0);
  CHECK(rig.gain("sound/day") > 0.0F);
  rig.run(1.5);
  CHECK(rig.director->loops().empty());
  rig.calls.clear();
  rig.run(60.0);
  CHECK(rig.calls.empty());
}

TEST_CASE("night comes slowly over the bed") {
  AmbienceRig rig;
  rig.enter("wood01");
  rig.run(3.0);
  rig.moment.hour = AmbienceHour::Night;
  rig.run(5.0);
  CHECK(rig.gain("sound/day") == doctest::Approx(std::sqrt(0.5F)).epsilon(0.05));
  CHECK(rig.gain("sound/night") == doctest::Approx(std::sqrt(0.5F)).epsilon(0.05));
  rig.run(6.0);
  CHECK(rig.loop("sound/day") == nullptr);
  CHECK(rig.gain("sound/night") == doctest::Approx(1.0F));
}

TEST_CASE("a map entered at night has only its night") {
  AmbienceRig rig;
  rig.moment.hour = AmbienceHour::Night;
  rig.enter("wood01");
  rig.run(3.0);
  CHECK(rig.loop("sound/day") == nullptr);
  CHECK_FALSE(rig.asked.contains("sound/day"));
  CHECK(rig.gain("sound/night") == doctest::Approx(1.0F));
}

TEST_CASE("rain brings the bed's rain sound") {
  AmbienceRig rig;
  rig.enter("wood01");
  rig.run(3.0);
  rig.moment.rain = 0.8F;
  rig.run(3.0);
  CHECK(rig.loop("sound/day") == nullptr);
  CHECK(rig.gain("sound/rain_bed") == doctest::Approx(1.0F));
}

TEST_CASE("wind raises the leaves") {
  AmbienceRig rig;
  rig.enter("yard", "bed: meadow");
  rig.run(3.0);
  CHECK(rig.gain("sound/grass") == doctest::Approx(0.4F));
  rig.moment.wind = 0.5F;
  rig.frame();
  CHECK(rig.gain("sound/grass") == doctest::Approx(0.6F));
  rig.moment.wind = 1.0F;
  rig.frame();
  CHECK(rig.gain("sound/grass") == doctest::Approx(0.8F));
}

TEST_CASE("a bed waits for its clip and one that is missing stays silent") {
  AmbienceRig rig;
  rig.loading.insert("sound/day");
  rig.enter("wood01");
  rig.run(3.0);
  CHECK(rig.gain("sound/day") == 0.0F);
  rig.loading.clear();
  rig.run(1.0);
  CHECK(rig.gain("sound/day") == doctest::Approx(std::sqrt(0.5F)).epsilon(0.03));
  rig.missing.insert("sound/leaves");
  rig.enter("yard", "bed: trees");
  rig.run(3.0);
  CHECK(rig.gain("sound/leaves") == 0.0F);
}

TEST_CASE("dialogue halves it, battle leaves almost nothing and a film silences it") {
  AmbienceRig rig;
  rig.enter("wood01");
  rig.run(3.0);
  rig.moment.scene = AmbienceScene::Talk;
  rig.run(0.25);
  CHECK(rig.gain("sound/day") == doctest::Approx(0.75F).epsilon(0.03));
  rig.run(1.0);
  CHECK(rig.gain("sound/day") == doctest::Approx(0.5F));
  rig.moment.scene = AmbienceScene::Battle;
  rig.run(1.5);
  CHECK(rig.gain("sound/day") == doctest::Approx(0.08F));
  rig.moment.scene = AmbienceScene::Silent;
  rig.run(1.5);
  CHECK(rig.gain("sound/day") == 0.0F);
  rig.moment.scene = AmbienceScene::Field;
  rig.run(1.5);
  CHECK(rig.gain("sound/day") == doctest::Approx(1.0F));
}

TEST_CASE("the original's outdoor maps have the bed of their region and the interiors none") {
  const dwe::test_support::StandInBasePacks packs{DWE_GAME_PACK};
  const auto catalog = loadAmbienceCatalog(packs.files());
  REQUIRE(catalog);
  const auto of = [&](std::string_view map) {
    return loadFieldAmbience(*catalog, packs.files(), map);
  };
  for (const std::string_view map : {"betl02", "koda00", "gias01", "twnb13", "stic01", "frzl02"}) {
    CAPTURE(map);
    CHECK(of(map).bed.has_value());
  }
  // The song already has the birds: only the water.
  CHECK_FALSE(of("mayo05").bed.has_value());
  CHECK(of("mayo05").animals.empty());
  CHECK(of("mayo05").loops.size() == 1);
  CHECK(of("trop02").animals.empty());
  for (const std::string_view map : {"betl03", "gcan11", "frzl17", "frzl18", "gkyo02", "omoc01"}) {
    CAPTURE(map);
    CHECK_FALSE(of(map).bed.has_value());
    CHECK(of(map).loops.empty());
    CHECK(of(map).animals.empty());
  }
}
