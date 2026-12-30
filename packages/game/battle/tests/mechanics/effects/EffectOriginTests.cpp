#include <EffectBodies.hpp>
#include <EffectRunner.hpp>
#include <EffectScript.hpp>
#include <SpeciesEffects.hpp>
#include <TestSupportUserAssets.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "EffectTestSupport.hpp"
#include "mechanics/effects/EffectFighters.hpp"
#include "mechanics/effects/EffectOrigins.hpp"

namespace dwe::game::battle::effect_tests {

namespace {

using assets::EffectBoneOffset;
using assets::EffectPoint;
using assets::SpeciesEffects;
using Entries = std::vector<EffectBoneOffset>;

// Two fighters that know how wide the species of the bone lists are.
class SizedFighters final : public TwoFighters {
public:
  using TwoFighters::TwoFighters;

  [[nodiscard]] std::optional<std::int32_t> radiusOf(std::string_view species) const override {
    static const std::map<std::string_view, std::int32_t> Radii{
        {"thin", 50}, {"near", 90}, {"twin", 110}, {"wide", 200}, {"beak", 100}};
    const auto found = Radii.find(species);
    return found != Radii.end() ? std::optional{found->second} : std::nullopt;
  }
};

std::optional<EffectPoint> originOf(const Entries& entries, std::string species,
                                    const SpeciesEffects* added) {
  const SizedFighters bodies{std::move(species), added};
  EffectFighters fighters;
  fighters.set(bodies);
  const auto origin = effectOriginOf(entries, bodies.body(0).value(), fighters);
  return origin ? std::optional{EffectPoint{.bone = origin->bone, .offset = origin->offset}}
                : std::nullopt;
}

const Entries Breath{{.species = "beak", .bone = 3, .offset = {0, 0, -40}},
                     {.species = "thin", .bone = 5, .offset = {10, 0, -90}},
                     {.species = "wide", .bone = 0, .offset = {0, -100, -70}}};
const Entries Punch{{.species = "thin", .bone = 0, .offset = {0, -50, -10}},
                    {.species = "near", .bone = 0, .offset = {0, -60, -20}},
                    {.species = "twin", .bone = 0, .offset = {0, -70, -30}},
                    {.species = "wide", .bone = 0, .offset = {0, -80, -40}},
                    {.species = "beak", .bone = 3, .offset = {0, 0, -50}}};

} // namespace

TEST_CASE("an effect whose bone list lacks an added species starts before its chest") {
  const SpeciesEffects none;
  CHECK(originOf(Breath, "pack:newcomer", &none) == EffectPoint{0, {0, -180, -100}});
}

TEST_CASE("an effect whose bone list lacks a base species has no start, as the original's") {
  CHECK_FALSE(originOf(Breath, "stranger", nullptr).has_value());
  CHECK_FALSE(originOf(Punch, "stranger", nullptr).has_value());
}

TEST_CASE("an added species' own entry of a bone list comes first") {
  const SpeciesEffects effects{.like = "beak", .origins = {}, .origin = EffectPoint{.bone = 1}};
  Entries entries = Breath;
  entries.push_back({.species = "pack:own", .bone = 7, .offset = {0, 5, 0}});
  CHECK(originOf(entries, "pack:own", &effects) == EffectPoint{7, {0, 5, 0}});
}

TEST_CASE("an added species borrows another's points, moved onto its model") {
  SpeciesEffects effects{.like = "beak", .origins = {}};
  SUBCASE("the point as it is, without a move") {
    CHECK(originOf(Breath, "pack:x", &effects) == EffectPoint{3, {0, 0, -40}});
  }
  SUBCASE("every point of a joint") {
    effects.origins = {{.bone = 3, .to = {.bone = 8, .offset = {0, 0, -15}}}};
    CHECK(originOf(Breath, "pack:x", &effects) == EffectPoint{8, {0, 0, -15}});
  }
  SUBCASE("the move for that very point before the joint's") {
    effects.origins = {
        {.bone = 3, .offset = {{0, 0, -99}}, .to = {.bone = 1, .offset = {}}},
        {.bone = 3, .offset = {{0, 0, -40}}, .to = {.bone = 9, .offset = {0, 0, -25}}},
        {.bone = 3, .to = {.bone = 8, .offset = {}}}};
    CHECK(originOf(Breath, "pack:x", &effects) == EffectPoint{9, {0, 0, -25}});
  }
  SUBCASE("a point on the fighter's place stays") {
    effects.like = "wide";
    effects.origins = {{.bone = 0, .to = {.bone = 8, .offset = {}}}};
    CHECK(originOf(Breath, "pack:x", &effects) == EffectPoint{0, {0, -100, -70}});
  }
}

TEST_CASE("a borrowed point on a joint the model lacks gives way to the species' own") {
  const SpeciesEffects effects{
      .like = "tall", .origins = {}, .origin = EffectPoint{.bone = 2, .offset = {0, 0, -5}}};
  const Entries entries{{.species = "tall", .bone = 33, .offset = {}}};
  CHECK(originOf(entries, "pack:x", &effects) == EffectPoint{2, {0, 0, -5}});
}

TEST_CASE("an effect that starts on the fighter's place takes the entry closest in radius") {
  SpeciesEffects effects{.like = {}, .origins = {}, .origin = EffectPoint{.bone = 2}};
  // `near` and `twin` are as far from its radius: the first one listed.
  CHECK(originOf(Punch, "pack:x", &effects) == EffectPoint{0, {0, -60, -20}});
  effects.always = true;
  CHECK(originOf(Punch, "pack:x", &effects) == EffectPoint{2, {}});
}

TEST_CASE("the user's disc, extracted: every effect starts on an added species") {
  const std::optional<std::filesystem::path> content = test_support::userContent();
  if (!content) {
    MESSAGE("DWE_CONTENT is not set: skipping the test on extracted content");
    return;
  }
  const SpeciesEffects none;
  const TwoFighters bodies{"pack:newcomer", &none};
  int listed = 0;
  int sounding = 0;
  for (const auto& entry : std::filesystem::directory_iterator{*content / "base" / "effect"}) {
    const auto script = extractedEffect(entry.path());
    if (!script || script->boneOffsets.empty()) {
      continue;
    }
    CAPTURE(entry.path().filename().string());
    ++listed;
    RecordingSounds sounds;
    EffectRunner runner{sounds};
    runner.setBodies(bodies);
    const std::size_t slot = runner.load(*script);
    runner.start(slot, 0, 1);
    CHECK(runner.running(slot));
    constexpr int Frames = 60;
    for (int frame = 0; frame < Frames; ++frame) {
      runner.tick();
    }
    sounding += sounds.log.empty() ? 0 : 1;
  }
  CHECK(listed > 0);
  CHECK(sounding * 2 >= listed);
}

} // namespace dwe::game::battle::effect_tests
