#include <AnimationClipSampling.hpp>
#include <AnimationClipSynthesis.hpp>
#include <AnimationPlayer.hpp>
#include <AssetsPak.hpp>
#include <AssetsPartnerClips.hpp>
#include <CharacterModel.hpp>
#include <FileSystem.hpp>
#include <TestSupportUserAssets.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <format>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "ContentMount.hpp"

using dwe::animation::addPartnerClips;
using dwe::animation::fixtures::Content;
using dwe::animation::fixtures::mountedContent;
using dwe::assets::AnimationClip;
using dwe::assets::CharacterModel;
using dwe::assets::ModelData;
using dwe::assets::PartnerClipBook;
using dwe::assets::PartnerClipRecipe;

namespace {

constexpr int TwoSecondsOfFrames = 120;

// The user's extracted content with the game pack on top: the species' models, the partner clip
// book and the starting partner's character model, whose folder the species' models sit beside.
struct Library {
  Content content;
  PartnerClipBook book;
  CharacterModel partner;
  std::filesystem::path speciesFolder;

  [[nodiscard]] auto modelOf(const std::string& species) const {
    const auto id =
        dwe::assets::AssetId::parse((speciesFolder / species / "model").generic_string());
    REQUIRE(id.has_value());
    return dwe::assets::loadModel(*content.vfs, *id);
  }

  [[nodiscard]] auto donorOf(const PartnerClipRecipe& recipe) const {
    return dwe::animation::partnerDonor(
        book, recipe, [&](std::string_view id) { return modelOf(std::string{id}); });
  }
};

std::optional<Library> openLibrary() {
  auto content = mountedContent(true);
  if (!content) {
    return std::nullopt;
  }
  const dwe::assets::VirtualFileSystem& vfs = *content->vfs;
  auto book = dwe::assets::loadPartnerClipBook(
      vfs, *dwe::assets::AssetId::parse(dwe::assets::PartnerClipBookAsset));
  REQUIRE_MESSAGE(book.has_value(), (book ? "" : book.error().message));
  auto partner =
      dwe::assets::loadCharacterModel(vfs, *dwe::assets::AssetId::parse("models/partner"));
  REQUIRE(partner.has_value());
  std::filesystem::path speciesFolder =
      std::filesystem::path{partner->model.str()}.parent_path().parent_path();
  return Library{.content = std::move(*content),
                 .book = std::move(*book),
                 .partner = std::move(*partner),
                 .speciesFolder = std::move(speciesFolder)};
}

// The clip ids a model has of its own.
std::vector<std::uint32_t> ownClipIds(const ModelData& model) {
  std::vector<std::uint32_t> own;
  for (const AnimationClip& clip : model.clips) {
    if (clip.id) {
      own.push_back(*clip.id);
    }
  }
  return own;
}

// Every clip the species has to have: those of the book the donor makes, the ones the partner's
// animations name and the donor's technique clips.
std::vector<std::uint32_t> wantedClips(const Library& library, const PartnerClipRecipe& recipe,
                                       const ModelData& donor,
                                       const std::vector<std::uint32_t>& unmade) {
  std::vector<std::uint32_t> wanted;
  for (const std::uint32_t id : library.book.clips) {
    if (std::ranges::find(unmade, id) == unmade.end()) {
      wanted.push_back(id);
    }
  }
  for (const auto& [animation, clip] : library.partner.animations) {
    wanted.push_back(clip);
  }
  for (const AnimationClip& clip : donor.clips) {
    if (!recipe.keepAll && clip.id && *clip.id >= library.book.firstTechnique) {
      wanted.push_back(*clip.id);
    }
  }
  return wanted;
}

// A clip the model does not keep lasts and moves as the donor's.
void checkClipFollowsDonor(const ModelData& model, const ModelData& donor,
                           const AnimationClip& clip) {
  const AnimationClip* from = donor.findClip(*clip.id);
  REQUIRE(from != nullptr);
  CHECK(clip.tickCount == from->tickCount);
  CHECK(clip.duration == doctest::Approx(from->duration));
  CHECK(clip.repeat.has_value() == from->repeat.has_value());
  const glm::vec3 moved = dwe::animation::rootMotion(model, clip, clip.duration);
  const glm::vec3 donorMoved = dwe::animation::rootMotion(donor, *from, from->duration);
  CHECK(glm::length(moved - donorMoved) < 1.0e-3F);
}

// Plays two seconds of the clip at 60 frames a second.
dwe::animation::AnimationPlayer& advanceTwoSeconds(dwe::animation::AnimationPlayer& player) {
  for (int frame = 0; frame < TwoSecondsOfFrames; ++frame) {
    player.advance(1.0F / 60.0F);
  }
  return player;
}

void checkJointsFinite(const dwe::animation::AnimationPlayer& player) {
  for (const glm::mat4& joint : player.jointMatrices()) {
    CHECK(std::isfinite(joint[3][0] + joint[3][1] + joint[3][2]));
  }
}

void checkSpeciesClips(const Library& library, const std::string& species,
                       const PartnerClipRecipe& recipe) {
  CAPTURE(species);
  auto model = library.modelOf(species);
  const auto donor = library.donorOf(recipe);
  REQUIRE(model.has_value());
  REQUIRE_MESSAGE(donor.has_value(), (donor ? "" : donor.error().message));
  const std::vector<std::uint32_t> own = ownClipIds(*model);
  const auto keeps = [&](std::uint32_t id) {
    return std::ranges::contains(own, id) &&
           (recipe.keepAll || std::ranges::contains(recipe.keep, id));
  };
  const auto made = addPartnerClips(*model, *donor, library.book, recipe);
  REQUIRE_MESSAGE(made.has_value(), (made ? "" : made.error().message));
  // Only a clip the donor lacks too is left out (28, the rebirth, which some partner forms of the
  // original lack): the field stands it in as it does for the donor. Every clip of the partner's
  // animations is there.
  for (const std::uint32_t id : made->unmade) {
    CAPTURE(id);
    CHECK(donor->findClip(id) == nullptr);
  }
  for (const std::uint32_t id : wantedClips(library, recipe, *donor, made->unmade)) {
    CAPTURE(id);
    const AnimationClip* clip = model->findClip(id);
    REQUIRE(clip != nullptr);
    if (!keeps(id)) {
      checkClipFollowsDonor(*model, *donor, *clip);
    }
    dwe::animation::AnimationPlayer player{*model};
    REQUIRE(player.play(*clip));
    checkJointsFinite(advanceTwoSeconds(player));
  }
}

// Makes the species' partner clips when it has a recipe, then checks its timing needs no repair
// and plays each of its clips; the microseconds a frame cost, if any was played.
std::optional<double> checkSpeciesTiming(const Library& library, const std::string& species) {
  auto model = library.modelOf(species);
  REQUIRE_MESSAGE(model.has_value(), (model ? "" : model.error().message));
  if (const auto recipe = library.book.species.find(species);
      recipe != library.book.species.end()) {
    const auto donor = library.donorOf(recipe->second);
    REQUIRE_MESSAGE(donor.has_value(), (donor ? "" : donor.error().message));
    REQUIRE(addPartnerClips(*model, *donor, library.book, recipe->second).has_value());
  }
  const std::vector<std::string> fixed = dwe::animation::repairClipTiming(*model);
  CHECK_MESSAGE(fixed.empty(), (fixed.empty() ? std::string{} : fixed.front()));
  const auto start = std::chrono::steady_clock::now();
  std::size_t frames = 0;
  for (const AnimationClip& clip : model->clips) {
    dwe::animation::AnimationPlayer player{*model};
    REQUIRE(player.play(clip));
    frames += TwoSecondsOfFrames;
    advanceTwoSeconds(player);
    CHECK(std::isfinite(player.time()));
    checkJointsFinite(player);
  }
  const std::chrono::duration<double, std::micro> took = std::chrono::steady_clock::now() - start;
  if (frames == 0) {
    return std::nullopt;
  }
  return took.count() / static_cast<double>(frames);
}

// Names the slowest species and warns when one is far slower than the median.
void reportCosts(std::vector<std::pair<double, std::string>>& costs) {
  REQUIRE_FALSE(costs.empty());
  std::ranges::sort(costs, std::greater{});
  std::string slowest;
  for (std::size_t i = 0; i < std::min<std::size_t>(5, costs.size()); ++i) {
    slowest += std::format(" {} {:.2f} us", costs[i].second, costs[i].first);
  }
  const double median = costs[costs.size() / 2].first;
  MESSAGE(std::format("{} species; median {:.2f} us a frame; slowest:{}", costs.size(), median,
                      slowest));
  WARN(costs.front().first < median * 20.0);
}

} // namespace

// Runs only when DWE_CONTENT names a content folder (packages/tooling/dev.sh mounts it). Every
// species of the game pack's book gets, from the user's extracted models, every clip the partner's
// field and battle code plays that its donor has, and its battle and technique clips last and move

// Runs only when DWE_CONTENT names a content folder (packages/tooling/dev.sh mounts it). Every
// species of the game pack's book gets, from the user's extracted models, every clip the partner's
// field and battle code plays that its donor has, and its battle and technique clips last and move
// as the donor's, so the battle's frames (steps, hits, effect spawns) line up with the donor's.
TEST_CASE("the user's disc, extracted: the partner clip book gives each species every clip") {
  const auto library = openLibrary();
  if (!library) {
    MESSAGE("DWE_CONTENT is not set: skipping the test on the extracted content");
    return;
  }
  for (const auto& [species, recipe] : library->book.species) {
    checkSpeciesClips(*library, species, recipe);
  }
}

// Runs only when DWE_CONTENT names a content folder. Every species model, with the book's clips
// for the species that have a recipe, needs no timing repair and plays two seconds of each clip at
// 60 frames a second with finite joints; the slowest species are named.
TEST_CASE("the user's disc, extracted: every species' clips have sound timing and a steady cost") {
  const auto library = openLibrary();
  if (!library) {
    MESSAGE("DWE_CONTENT is not set: skipping the test on the extracted content");
    return;
  }
  std::vector<std::pair<double, std::string>> costs;
  const auto folder = library->content.folder / "base" / library->speciesFolder;
  for (const auto& entry : std::filesystem::directory_iterator{folder}) {
    const std::string species = entry.path().filename().string();
    if (!std::filesystem::exists(entry.path() / "model.glb")) {
      continue;
    }
    CAPTURE(species);
    if (const auto cost = checkSpeciesTiming(*library, species)) {
      costs.emplace_back(*cost, species);
    }
  }
  reportCosts(costs);
}
