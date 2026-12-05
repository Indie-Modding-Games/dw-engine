#include <AnimationClipSampling.hpp>
#include <AnimationPlayer.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <format>
#include <fstream>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "ChibiFixtures.hpp"
#include "ContentMount.hpp"

using dwe::animation::BodyPart;
using dwe::animation::BodyRatio;
using dwe::animation::BodyShape;
using dwe::animation::buildChibiRig;
using dwe::animation::ChibiOverride;
using dwe::animation::ChibiRig;
using dwe::animation::classifyChibi;
using dwe::animation::lowestPoint;
using dwe::animation::fixtures::Content;
using dwe::animation::fixtures::gameOverrides;
using dwe::animation::fixtures::gamePackText;
using dwe::animation::fixtures::gameProfile;
using dwe::animation::fixtures::jointsOf;
using dwe::animation::fixtures::mountedContent;
using dwe::animation::fixtures::Poses;
using dwe::animation::fixtures::ProfileHeader;
using dwe::animation::fixtures::RigWalk;
using dwe::assets::ModelData;
using dwe::assets::NodeTransform;

// Runs only when DWE_CONTENT names a content folder: every original model (each species and the
// player's character) is measured, and the profile they make is the game pack's
// (models/chibi_profile.yaml). With DWE_CHIBI_PROFILE_OUT set it writes that file instead (how
// the profile is made: `DWE_CONTENT=<content> DWE_CHIBI_PROFILE_OUT=<game pack>/models/
// chibi_profile.yaml dwe_animation_tests -tc='*chibi profile*'`).
TEST_CASE("the user's disc, extracted: the chibi profile is the original models' proportions") {
  const auto content = mountedContent();
  if (!content) {
    MESSAGE("DWE_CONTENT is not set: skipping the test on the extracted content");
    return;
  }
  const auto overrides = gameOverrides();
  std::vector<std::pair<BodyShape, dwe::animation::BodyMeasure>> measured;
  std::vector<std::string> names;
  std::string table;
  std::vector<std::filesystem::path> folders;
  for (const auto& entry : std::filesystem::directory_iterator{content->folder / "base/digimon"}) {
    folders.push_back(entry.path());
  }
  std::ranges::sort(folders);
  for (const auto& folder : folders) {
    const std::string species = folder.filename().string();
    const auto model = dwe::assets::loadModel(
        *content->vfs, *dwe::assets::AssetId::parse(std::format("digimon/{}/model", species)));
    if (!model || !model->skin) {
      continue;
    }
    const auto override = overrides.find(species);
    const ChibiOverride* given = override != overrides.end() ? &override->second : nullptr;
    // A species turned off is a round body (a head and a body in one piece): no shape to compare.
    if (given != nullptr && given->off) {
      continue;
    }
    const auto found = classifyChibi(*model, given);
    if (found.shape == BodyShape::Unknown) {
      continue;
    }
    const auto measure =
        dwe::animation::measureBody(*model, found, dwe::animation::restJoints(*model));
    // An enemy's model is often a species' own: a model counts once.
    const bool again = std::ranges::any_of(measured, [&](const auto& seen) {
      return seen.first == found.shape && seen.second.ratios == measure.ratios;
    });
    if (again) {
      continue;
    }
    measured.emplace_back(found.shape, measure);
    names.push_back(species);
    table += std::format("{} {}", species, dwe::animation::nameOf(found.shape));
    for (const auto ratio : dwe::animation::BodyRatios) {
      if (const auto value = measure[ratio]) {
        table += std::format(" {} {:.3f}", dwe::animation::nameOf(ratio), *value);
      }
    }
    table += "\n";
  }
  MESSAGE(table);
  const auto profile = dwe::animation::profileOf(measured);
  CHECK(profile.find(BodyShape::Biped) != nullptr);
  CHECK(profile.find(BodyShape::Quadruped) != nullptr);
  if (const char* out = std::getenv("DWE_CHIBI_PROFILE_OUT")) {
    std::ofstream file{out};
    file << ProfileHeader << dwe::animation::writeChibiProfile(profile);
    MESSAGE(std::format("wrote {}", out));
    return;
  }
  const auto stored = dwe::animation::parseChibiProfile(gamePackText("models/chibi_profile.yaml"));
  REQUIRE(stored.has_value());
  CHECK(dwe::animation::writeChibiProfile(*stored) == dwe::animation::writeChibiProfile(profile));
  // The detector finds every original model already chibi (the few it cannot measure, without a
  // trunk, it leaves alone too): drawn as it is.
  for (const std::string& species : names) {
    CAPTURE(species);
    const auto model = dwe::assets::loadModel(
        *content->vfs, *dwe::assets::AssetId::parse(std::format("digimon/{}/model", species)));
    const auto override = overrides.find(species);
    const ChibiRig rig =
        buildChibiRig(*model, *stored, override != overrides.end() ? &override->second : nullptr);
    const bool hasRatios = std::ranges::any_of(rig.measure.ratios,
                                               [](const auto& value) { return value.has_value(); });
    CHECK(rig.alreadyChibi == hasRatios);
    CHECK_FALSE(rig.active);
  }
}

// Runs only when DWE_CONTENT names a content folder: the test species are found as the body they
// are, and reshaped as a model from elsewhere would be (against a profile made for it: a head a
// third bigger, limbs, hands and feet a fifth shorter), on every frame of their idle and walk the
// chibi's lowest point stays near the original's.

namespace {

struct Expected {
  const char* species;
  BodyShape shape;
  std::uint32_t head;
};

std::optional<ModelData> loadSpecies(const dwe::assets::VirtualFileSystem& vfs,
                                     std::string_view species) {
  auto model = dwe::assets::loadModel(
      vfs, *dwe::assets::AssetId::parse(std::format("digimon/{}/model", species)));
  if (!model) {
    return std::nullopt;
  }
  return std::move(*model);
}

// The profile a model from elsewhere would be reshaped against: a head a third bigger, limbs,
// hands and feet a fifth shorter than the model's own.
dwe::animation::ChibiProfile reshapedProfile(const ModelData& model,
                                             const dwe::animation::ChibiClassification& found) {
  const auto own = dwe::animation::measureBody(model, found, dwe::animation::restJoints(model));
  dwe::animation::ChibiProfile reshaped;
  auto& ranges = reshaped.shapes[found.shape];
  for (const auto ratio : dwe::animation::BodyRatios) {
    const auto r = static_cast<std::size_t>(ratio);
    if (own.ratios[r]) {
      const bool head = ratio == BodyRatio::HeadSize || ratio == BodyRatio::HeadWidth;
      const float to = *own.ratios[r] * (head ? 1.3F : 0.8F);
      ranges.ranges[r] = dwe::animation::ChibiRange{.low = to, .median = to, .high = to};
    }
  }
  return reshaped;
}

void logRig(const std::string& species, const ChibiRig& rig) {
  std::string parts;
  for (const BodyPart part : rig.classification.parts) {
    parts += std::format(" {}", dwe::animation::nameOf(part));
  }
  MESSAGE(std::format("{}:{} | head {} hand {} arm {} leg {} tail {} wing {}{}", species, parts,
                      rig.proportions.head, rig.proportions.hand, rig.proportions.arm,
                      rig.proportions.leg, rig.proportions.tail, rig.proportions.wing,
                      rig.lift ? std::format(" | flies, lift {:.1f}", *rig.lift) : ""));
}

// The model's height at rest: its highest vertex over the original's lowest point.
float restHeight(const ModelData& model, const Poses& at) {
  float high = -1e9F;
  for (const auto& primitive : model.primitives) {
    for (const auto& vertex : primitive.vertices) {
      high = std::max(high, vertex.position.y);
    }
  }
  return high - lowestPoint(model, at.original);
}

// The lowest of the rig's ground points under these joints.
float groundOf(const ChibiRig& rig, std::span<const glm::mat4> joints) {
  float low = 1e9F;
  for (const auto& point : rig.ground) {
    low = std::min(low, (joints[point.joint] * glm::vec4{point.position, 1.0F}).y);
  }
  return low;
}

// Every frame of a clip, the chibi's feet are as high as the original's and nothing goes lower
// than the original's lowest.
void checkClipOnGround(const ModelData& model, const ChibiRig& rig, std::uint32_t clip,
                       float height) {
  CAPTURE(clip);
  RigWalk walk{model, rig};
  if (!walk.play(clip)) {
    return;
  }
  float worst = 0.0F;
  float lowest = 1e9F;
  float originalLowest = 1e9F;
  for (int frame = 0; frame < 120; ++frame) {
    walk.step();
    const auto original = walk.player().jointMatrices();
    if (!rig.lift) {
      worst = std::max(worst, std::abs(groundOf(rig, walk.chibi()) - groundOf(rig, original)));
    }
    lowest = std::min(lowest, lowestPoint(model, walk.chibi()));
    originalLowest = std::min(originalLowest, lowestPoint(model, original));
  }
  CHECK(worst < 1e-3F * height);
  CHECK(lowest > originalLowest - (0.02F * height));
}

void checkTestSpecies(const dwe::assets::VirtualFileSystem& vfs, const Expected& expected) {
  const std::string species = expected.species;
  CAPTURE(species);
  const auto model = loadSpecies(vfs, species);
  REQUIRE(model.has_value());
  CHECK_FALSE(buildChibiRig(*model, gameProfile()).active);
  const auto found = classifyChibi(*model);
  const ChibiRig rig = buildChibiRig(*model, reshapedProfile(*model, found));
  REQUIRE(rig.active);
  logRig(species, rig);
  CHECK(rig.classification.shape == expected.shape);
  CHECK(rig.classification.head == std::optional{expected.head});
  std::vector<NodeTransform> rest(model->nodes.size());
  dwe::animation::restPose(*model, rest);
  const Poses at = jointsOf(*model, rig, rest);
  // At rest nothing goes lower than the original's lowest point (an arm may come 1 unit closer).
  CHECK(lowestPoint(*model, at.chibi) > lowestPoint(*model, at.original) - 1.5F);
  const float height = restHeight(*model, at);
  for (const std::uint32_t clip : {0U, 2U}) {
    checkClipOnGround(*model, rig, clip, height);
  }
}

// What the detection finds for every species with the game pack's overrides, for the log, and
// the species the overrides single out.
std::string detectionSummary(const Content& content,
                             const dwe::animation::ChibiOverrides& overrides) {
  std::string summary;
  for (const auto& entry : std::filesystem::directory_iterator{content.folder / "base/digimon"}) {
    const std::string species = entry.path().filename().string();
    const auto model = loadSpecies(*content.vfs, species);
    if (!model) {
      continue;
    }
    const auto override = overrides.find(species);
    const ChibiOverride* given = override != overrides.end() ? &override->second : nullptr;
    const auto found = classifyChibi(*model, given);
    if (species == "etem") {
      CHECK(found.head == std::optional<std::uint32_t>{4});
    }
    if (species == "jiji") {
      CHECK(found.arms == 2);
      CHECK(found.wings == 0);
    }
    summary += std::format("{} {} legs {} arms {} wings {} tails {} head {}\n", species,
                           dwe::animation::nameOf(found.shape), found.legs, found.arms, found.wings,
                           found.tails, found.head ? int(*found.head) : -1);
  }
  return summary;
}

} // namespace

// Runs only when DWE_CONTENT names a content folder: the test species are found as the body they
// are, and reshaped as a model from elsewhere would be (against a profile made for it: a head a
// third bigger, limbs, hands and feet a fifth shorter), on every frame of their idle and walk the
// chibi's lowest point stays near the original's.
TEST_CASE(
    "the user's disc, extracted: chibi detection and feet on the ground for the test species") {
  const auto content = mountedContent();
  if (!content) {
    MESSAGE("DWE_CONTENT is not set: skipping the test on the extracted content");
    return;
  }
  // The player (boys), Agumon, Angemon, Andromon, Garurumon, Birdramon and Seadramon.
  for (const Expected& expected :
       {Expected{"boys", BodyShape::Biped, 3}, Expected{"agum", BodyShape::Biped, 3},
        Expected{"ange", BodyShape::Biped, 3}, Expected{"andr", BodyShape::Biped, 3},
        Expected{"garu", BodyShape::Quadruped, 4}, Expected{"bird", BodyShape::Winged, 4},
        Expected{"sead", BodyShape::Serpent, 3}}) {
    checkTestSpecies(*content->vfs, expected);
  }
}

// Every override names a species there is, and the ones that fix a part do.
TEST_CASE("the user's disc, extracted: the overrides name species and detection follows them") {
  const auto content = mountedContent();
  if (!content) {
    MESSAGE("DWE_CONTENT is not set: skipping the test on the extracted content");
    return;
  }
  const auto overrides = gameOverrides();
  for (const auto& [species, override] : overrides) {
    CAPTURE(species);
    CHECK(std::filesystem::exists(content->folder / "base/digimon" / species / "model.glb"));
  }
  MESSAGE(detectionSummary(*content, overrides));
}
