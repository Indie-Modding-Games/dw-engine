#include <AnimationClipSynthesis.hpp>
#include <AssetsPak.hpp>
#include <AssetsPartnerClips.hpp>
#include <CharacterModel.hpp>
#include <DigimonTable.hpp>
#include <FileSystem.hpp>
#include <ModelData.hpp>
#include <PartnerClipFallbacks.hpp>
#include <RaiseTable.hpp>
#include <Ruleset.hpp>
#include <SpeciesExtra.hpp>
#include <TestSupportUserAssets.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <filesystem>
#include <format>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace {

using namespace dwe;

// The rulesets whose species patches let new species in as partners.
constexpr std::array<std::string_view, 3> ExtraRulesets{"todas", "todas_oculto",
                                                        "todas_oculto_mega"};
constexpr std::uint32_t IdleClip = 0;

struct ClipsContent {
  assets::VirtualFileSystem vfs;
  assets::PartnerClipBook book;
  assets::CharacterModel partner;
  std::filesystem::path speciesFolder;
};

std::optional<ClipsContent> openContent(const assets::DiskFileSystem& disk,
                                        const std::filesystem::path& content) {
  auto packs = assets::findPacks(disk, content);
  REQUIRE(packs.has_value());
  packs->packs.push_back({.path = DWE_GAME_PACK, .kind = assets::FoundPack::Kind::Folder});
  const auto opened = assets::openPacks(disk, packs->packs, assets::PackOrigin::Engine);
  REQUIRE_MESSAGE(opened.has_value(), (opened ? "" : opened.error().message));
  auto vfs = assets::VirtualFileSystem::mount(opened->locations);
  REQUIRE_MESSAGE(vfs.has_value(), (vfs ? "" : vfs.error().message));
  auto book =
      assets::loadPartnerClipBook(*vfs, *assets::AssetId::parse(assets::PartnerClipBookAsset));
  REQUIRE_MESSAGE(book.has_value(), (book ? "" : book.error().message));
  auto partner = assets::loadCharacterModel(*vfs, *assets::AssetId::parse("models/partner"));
  REQUIRE(partner.has_value());
  const std::filesystem::path folder =
      std::filesystem::path{partner->model.str()}.parent_path().parent_path();
  return ClipsContent{.vfs = std::move(*vfs),
                      .book = std::move(*book),
                      .partner = std::move(*partner),
                      .speciesFolder = folder};
}

// The user's extracted content (DWE_CONTENT) opened on `disk`, or none when it is not set.
std::optional<ClipsContent> userClipsContent(const assets::DiskFileSystem& disk) {
  const std::optional<std::filesystem::path> path = test_support::userContent();
  if (!path) {
    MESSAGE("DWE_CONTENT is not set: skipping the test on the extracted content");
    return std::nullopt;
  }
  std::optional<ClipsContent> content = openContent(disk, *path);
  REQUIRE(content.has_value());
  return content;
}

assets::RaiseTable clipsRaiseTable(const ClipsContent& content) {
  auto raise = assets::loadRaiseTable(content.vfs, *assets::AssetId::parse("data/raise"));
  REQUIRE(raise.has_value());
  return std::move(*raise);
}

std::optional<assets::ModelData> modelOf(const ClipsContent& content, std::string_view species) {
  const auto id = assets::AssetId::parse(
      (content.speciesFolder / std::string{species} / "model").generic_string());
  REQUIRE(id.has_value());
  auto model = assets::loadModel(content.vfs, *id);
  return model ? std::optional{std::move(*model)} : std::nullopt;
}

// What the field gives a partner drawn as `species` (SpeciesModels::loadActor): its recipe's clips,
// the ruleset's stand-ins, then the walk or idle for any partner animation still missing. Returns
// the clips that last step had to fill.
std::map<std::uint32_t, std::uint32_t>
asPartner(const ClipsContent& content, std::string_view species, assets::ModelData& model,
          const std::map<std::uint32_t, std::uint32_t>& standIns) {
  if (const assets::PartnerClipRecipe* recipe = content.book.find(species)) {
    const auto donor = animation::partnerDonor(content.book, *recipe, [&](std::string_view id) {
      auto model = modelOf(content, id);
      return model ? core::Result<assets::ModelData>{std::move(*model)}
                   : core::fail(std::format("no model for {}", id));
    });
    REQUIRE_MESSAGE(donor.has_value(), (donor ? "" : donor.error().message));
    const auto made = animation::addPartnerClips(model, *donor, content.book, *recipe);
    REQUIRE_MESSAGE(made.has_value(), (made ? "" : made.error().message));
  }
  std::ignore = assets::addClipStandIns(model, standIns);
  auto fallbacks = app::partnerClipFallbacks(
      content.partner, [&](std::uint32_t clip) { return model.findClip(clip) != nullptr; });
  std::ignore = assets::addClipStandIns(model, fallbacks);
  return fallbacks;
}

// Every clip a partner plays (the book's and its techniques') is there, moves and ends.
void checkPlayedClips(const ClipsContent& content, const assets::DigimonRow& row,
                      const assets::ModelData& own, const assets::ModelData& model) {
  std::vector<std::uint32_t> wanted = content.book.clips;
  for (std::size_t slot = 0; slot < row.moves.size(); ++slot) {
    if (row.moves.at(slot)) {
      wanted.push_back(content.book.firstTechnique + static_cast<std::uint32_t>(slot));
    }
  }
  const assets::AnimationClip* idle = own.findClip(IdleClip);
  REQUIRE(idle != nullptr);
  for (const std::uint32_t clip : wanted) {
    CAPTURE(clip);
    const assets::AnimationClip* played = model.findClip(clip);
    REQUIRE(played != nullptr);
    CHECK(played->duration > 0.0F);
    CHECK(assets::clipMoves(*played));
    // A technique clip that repeats never ends: the battle would wait on it.
    if (clip >= content.book.firstTechnique) {
      CHECK_FALSE(played->repeat.has_value());
    }
    if (clip != IdleClip) {
      CHECK(played->name != std::format("{} as {}", idle->name, clip));
    }
  }
}

// Its own clips that move stay as the disc has them.
void checkOwnClipsKept(const ClipsContent& content, std::string_view id,
                       const assets::ModelData& own, const assets::ModelData& model) {
  for (const assets::AnimationClip& clip : own.clips) {
    CAPTURE(clip.name);
    const assets::AnimationClip* kept = clip.id ? model.findClip(*clip.id) : nullptr;
    if (const assets::PartnerClipRecipe* recipe = content.book.find(id);
        (recipe != nullptr && !recipe->keepAll) || !assets::clipMoves(clip)) {
      continue;
    }
    REQUIRE(kept != nullptr);
    CHECK(kept->name == clip.name);
    CHECK(kept->channels.size() == clip.channels.size());
  }
}

} // namespace

// Runs only when DWE_CONTENT names a content folder (packages/tooling/dev.sh mounts it). Every
// species a ruleset lets in as a partner plays, for every clip the partner's field, care, gym,
// story and battle code asks for and for each technique of its row, a clip that moves and is not
// its idle (apps/docs/modules/content/extra-species-animations.md).
TEST_CASE("the user's disc, extracted: every new partner species plays every partner clip") {
  const assets::DiskFileSystem disk;
  const std::optional<ClipsContent> content = userClipsContent(disk);
  if (!content) {
    return;
  }
  const assets::RaiseTable raise = clipsRaiseTable(*content);

  std::set<std::string> checked;
  for (const std::string_view name : ExtraRulesets) {
    CAPTURE(name);
    const auto rules = ruleset::loadRuleset(content->vfs, name);
    REQUIRE_MESSAGE(rules.has_value(), (rules ? "" : rules.error().message));
    const auto extra = ruleset::readSpeciesExtra(*rules);
    REQUIRE_MESSAGE(extra.has_value(), (extra ? "" : extra.error().message));
    const auto species = ruleset::loadPatchedDigimonTable(content->vfs, *rules);
    REQUIRE_MESSAGE(species.has_value(), (species ? "" : species.error().message));
    for (const auto& [id, patch] : extra->species) {
      if (raise.find(id) != nullptr) {
        continue;
      }
      CAPTURE(id);
      checked.insert(id);
      const assets::DigimonRow* row = species->find(id);
      REQUIRE(row != nullptr);
      auto model = modelOf(*content, id);
      REQUIRE(model.has_value());
      const auto own = *model;
      const auto filled = asPartner(*content, id, *model, patch.clips);
      CHECK_MESSAGE(filled.empty(), "clips left to the walk or idle: ", filled.size());

      checkPlayedClips(*content, *row, own, *model);
      checkOwnClipsKept(*content, id, own, *model);
    }
  }
  CHECK(checked.size() == 60);
}

// The original's partner forms get nothing made or stood in: no recipe, no ruleset stand-in, and
// the field plays their own clips as the disc has them.
TEST_CASE("the user's disc, extracted: the original's partners keep their own clips") {
  const assets::DiskFileSystem disk;
  const std::optional<ClipsContent> content = userClipsContent(disk);
  if (!content) {
    return;
  }
  const assets::RaiseTable raise = clipsRaiseTable(*content);
  std::vector<ruleset::SpeciesExtra> extras;
  for (const std::string_view name :
       {"original", "oculto", "oculto_mega", "todas", "todas_oculto", "todas_oculto_mega"}) {
    const auto rules = ruleset::loadRuleset(content->vfs, name);
    REQUIRE_MESSAGE(rules.has_value(), (rules ? "" : rules.error().message));
    auto extra = ruleset::readSpeciesExtra(*rules);
    REQUIRE_MESSAGE(extra.has_value(), (extra ? "" : extra.error().message));
    extras.push_back(std::move(*extra));
  }
  std::size_t compared = 0;
  for (const assets::RaiseRow& raised : raise.raise) {
    if (!raised.digimon) {
      continue;
    }
    const std::string& id = *raised.digimon;
    auto model = modelOf(*content, id);
    if (!model || model->clips.empty()) {
      continue;
    }
    CAPTURE(id);
    CHECK(content->book.find(id) == nullptr);
    for (const ruleset::SpeciesExtra& extra : extras) {
      const ruleset::SpeciesPatch* patch = extra.find(id);
      CHECK((patch == nullptr || patch->clips.empty()));
    }
    const auto own = *model;
    std::ignore = asPartner(*content, id, *model, {});
    for (const assets::AnimationClip& clip : own.clips) {
      CAPTURE(clip.name);
      const assets::AnimationClip* kept = clip.id ? model->findClip(*clip.id) : nullptr;
      REQUIRE(kept != nullptr);
      CHECK(kept->name == clip.name);
      CHECK(kept->tickCount == clip.tickCount);
      CHECK(kept->channels.size() == clip.channels.size());
    }
    ++compared;
  }
  CHECK(compared >= 60);
}

// Any species can be the partner through the developer's evolve, the story scenes' character
// copies too: each walks and runs on a clip that moves, as the scripted walks and the field ask.
TEST_CASE("the user's disc, extracted: every species with a model walks and runs as the partner") {
  const assets::DiskFileSystem disk;
  const std::optional<ClipsContent> content = userClipsContent(disk);
  if (!content) {
    return;
  }
  const auto table =
      assets::loadDigimonTable(content->vfs, *assets::AssetId::parse("data/digimon"));
  REQUIRE_MESSAGE(table.has_value(), (table ? "" : table.error().message));
  constexpr std::array<std::uint32_t, 2> MovingClips{2, 4};
  std::size_t checked = 0;
  for (const assets::DigimonRow& row : table->digimon) {
    auto model = modelOf(*content, row.id);
    if (!model || model->clips.empty() || model->findClip(IdleClip) == nullptr) {
      continue;
    }
    CAPTURE(row.id);
    const std::string idleName = model->findClip(IdleClip)->name;
    std::ignore = asPartner(*content, row.id, *model, {});
    for (const std::uint32_t clip : MovingClips) {
      CAPTURE(clip);
      const assets::AnimationClip* played = model->findClip(clip);
      REQUIRE(played != nullptr);
      CHECK(played->name != std::format("{} as {}", idleName, clip));
      CHECK(assets::clipMoves(*played));
    }
    ++checked;
  }
  CHECK(checked >= 150);
}
