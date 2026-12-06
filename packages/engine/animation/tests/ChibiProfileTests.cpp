#include <AnimationClipSampling.hpp>
#include <AnimationPlayer.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <sstream>
#include <string>
#include <tuple>
#include <vector>

#include "ChibiFixtures.hpp"

using dwe::animation::BodyPart;
using dwe::animation::BodyRatio;
using dwe::animation::BodyShape;
using dwe::animation::buildChibiRig;
using dwe::animation::ChibiRig;
using dwe::animation::fixtures::biped;
using dwe::animation::fixtures::gamePackText;
using dwe::animation::fixtures::gameProfile;
using dwe::animation::fixtures::madeUpBiped;
using dwe::assets::ModelData;

TEST_CASE("chibi: the original models' profile has a range for each body shape's main ratios") {
  const auto& profile = gameProfile();
  const auto* biped = profile.find(BodyShape::Biped);
  REQUIRE(biped != nullptr);
  for (const auto ratio :
       {BodyRatio::Head, BodyRatio::Torso, BodyRatio::HeadSize, BodyRatio::HeadWidth,
        BodyRatio::Arm, BodyRatio::Leg, BodyRatio::Hand, BodyRatio::Foot}) {
    CAPTURE(dwe::animation::nameOf(ratio));
    CHECK((*biped)[ratio].has_value());
  }
  // The original's bipeds are chibi: the head is well over a third of the height.
  CHECK((*biped)[BodyRatio::Head]->median > 0.4F);
  const auto* quadruped = profile.find(BodyShape::Quadruped);
  REQUIRE(quadruped != nullptr);
  for (const auto ratio :
       {BodyRatio::Head, BodyRatio::Torso, BodyRatio::HeadSize, BodyRatio::Leg, BodyRatio::Foot}) {
    CAPTURE(dwe::animation::nameOf(ratio));
    CHECK((*quadruped)[ratio].has_value());
  }
}

TEST_CASE("chibi: a profile is made from measured models, written and read back") {
  std::vector<std::pair<BodyShape, dwe::animation::BodyMeasure>> models;
  for (int i = 0; i <= 10; ++i) {
    dwe::animation::BodyMeasure measure;
    measure.ratios[static_cast<std::size_t>(BodyRatio::Head)] =
        0.3F + (0.03F * static_cast<float>(i));
    if (i < 2) {
      measure.ratios[static_cast<std::size_t>(BodyRatio::Tail)] = 1.0F;
    }
    models.emplace_back(BodyShape::Biped, measure);
  }
  models.emplace_back(BodyShape::Unknown, dwe::animation::BodyMeasure{});
  const auto profile = dwe::animation::profileOf(models);
  REQUIRE(profile.shapes.size() == 1);
  const auto& biped = *profile.find(BodyShape::Biped);
  CHECK(biped.models == 11);
  REQUIRE(biped[BodyRatio::Head].has_value());
  CHECK(biped[BodyRatio::Head]->low == doctest::Approx(0.3F));
  CHECK(biped[BodyRatio::Head]->median == doctest::Approx(0.45F));
  CHECK(biped[BodyRatio::Head]->high == doctest::Approx(0.6F));
  CHECK(biped[BodyRatio::Head]->samples == 11);
  // Two models are too few for a range.
  CHECK_FALSE(biped[BodyRatio::Tail].has_value());

  const std::string written = dwe::animation::writeChibiProfile(profile);
  const auto read = dwe::animation::parseChibiProfile(written);
  REQUIRE_MESSAGE(read.has_value(), (read ? "" : read.error().message));
  CHECK(dwe::animation::writeChibiProfile(*read) == written);
  for (const char* bad : {"shapes: {blob: {models: 1}}", "shapes: {biped: {nose: {low: 1}}}",
                          "shapes: {biped: {head: {low: 0.5, median: 0.4, high: 0.6}}}",
                          "shapes: {biped: {head: {low: 0.5}}}", "ranges: {}"}) {
    CAPTURE(bad);
    CHECK_FALSE(dwe::animation::parseChibiProfile(bad).has_value());
  }
}

TEST_CASE("chibi: the game pack's profile parses") {
  const auto read = dwe::animation::parseChibiProfile(gamePackText("models/chibi_profile.yaml"));
  CHECK_MESSAGE(read.has_value(), (read ? "" : read.error().message));
}

TEST_CASE("chibi: an override turns a species off, or sets its shape, head, parts and factors") {
  const auto read = dwe::animation::parseChibiOverrides(R"(species:
  abcd: {off: true}
  efgh:
    shape: quadruped
    head: 4
    parts: {5: wing, 11: tail}
    scale: {head: 2, leg: 0.5}
)");
  REQUIRE_MESSAGE(read.has_value(), (read ? "" : read.error().message));
  CHECK(read->at("abcd").off);
  const auto& efgh = read->at("efgh");
  CHECK(efgh.shape == std::optional{BodyShape::Quadruped});
  CHECK(efgh.head == std::optional<std::uint32_t>{4});
  CHECK(efgh.parts.at(5) == BodyPart::Wing);
  CHECK(efgh.scale.at("leg") == 0.5F);

  const ModelData model = madeUpBiped();
  CHECK_FALSE(buildChibiRig(model, gameProfile(), &read->at("abcd")).active);
  const ChibiRig rig = buildChibiRig(model, gameProfile(), &efgh);
  CHECK(rig.classification.shape == BodyShape::Quadruped);
  CHECK(rig.classification.parts[6] == BodyPart::Wing);
  CHECK(rig.classification.parts[12] == BodyPart::Tail);
  CHECK(rig.proportions.head == 2.0F);

  for (const char* bad :
       {"species: {abcd: {shape: blob}}", "species: {abcd: {scale: {head: 9}}}",
        "species: {abcd: {parts: {x: leg}}}", "kinds: {}", "species: {abcd: {colour: red}}"}) {
    CAPTURE(bad);
    CHECK_FALSE(dwe::animation::parseChibiOverrides(bad).has_value());
  }
}

TEST_CASE("chibi: the game pack's overrides parse") {
  std::ifstream file{std::filesystem::path{DWE_GAME_PACK_DIR} / "models/chibi.yaml"};
  REQUIRE(file.good());
  std::stringstream text;
  text << file.rdbuf();
  const auto read = dwe::animation::parseChibiOverrides(text.str());
  CHECK_MESSAGE(read.has_value(), (read ? "" : read.error().message));
}
