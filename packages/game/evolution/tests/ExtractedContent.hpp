#pragma once

#include <AssetsPak.hpp>
#include <Evolution.hpp>
#include <FileSystem.hpp>
#include <Ruleset.hpp>
#include <TestSupportUserAssets.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string_view>
#include <utility>

#include "fixture.hpp"

namespace dwe::game::evolution {

using testing::errorOf;
using testing::valueOf;

// The extracted content with the game pack, or nothing when DWE_CONTENT is not set
// (packages/tooling/dev.sh mounts it).
inline std::optional<assets::VirtualFileSystem> mountContent(const assets::DiskFileSystem& disk) {
  const std::optional<std::filesystem::path> mountedContent = dwe::test_support::userContent();
  if (!mountedContent) {
    return std::nullopt;
  }
  const std::filesystem::path& content = *mountedContent;
  auto found = assets::findPacks(disk, content);
  REQUIRE_MESSAGE(found.has_value(), errorOf(found));
  found->packs.push_back({.path = DWE_GAME_PACK, .kind = assets::FoundPack::Kind::Folder});
  const auto opened = assets::openPacks(disk, found->packs, dwe::assets::PackOrigin::Engine);
  REQUIRE_MESSAGE(opened.has_value(), errorOf(opened));
  auto vfs = assets::VirtualFileSystem::mount(opened->locations);
  REQUIRE_MESSAGE(vfs.has_value(), errorOf(vfs));
  return std::move(*vfs);
}

inline Evolution loadRulesetEvolution(const assets::VirtualFileSystem& vfs, std::string_view id) {
  const auto ruleset = ruleset::loadRuleset(vfs, id);
  REQUIRE_MESSAGE(ruleset.has_value(), errorOf(ruleset));
  auto loaded = Evolution::load(vfs, *ruleset);
  REQUIRE_MESSAGE(loaded.has_value(), errorOf(loaded));
  return std::move(*loaded);
}

inline Evolution loadOriginal(const assets::VirtualFileSystem& vfs) {
  return loadRulesetEvolution(vfs, ruleset::OriginalRuleset);
}

inline constexpr std::string_view Skipping =
    "DWE_CONTENT is not set: skipping the evolution on extracted content";

inline Species idOf(const Evolution& evolution, std::string_view id) {
  const auto species = evolution.tables().find(id);
  REQUIRE_MESSAGE(species.has_value(), id);
  return valueOf(species);
}

// Random inputs of a form, over the whole range of each value.
inline EvolutionInputs randomInputs(Species species, ruleset::Random& random) {
  constexpr std::int32_t MaxHpMp = 10000;
  constexpr std::int32_t MaxStat = 1000;
  constexpr std::int32_t MaxWeight = 100;
  constexpr std::int32_t MaxCare = 30;
  constexpr std::int32_t MaxPercent = 101;
  constexpr std::int32_t MaxBattles = 120;
  constexpr std::int32_t MaxMoves = 60;
  constexpr std::int32_t MaxHours = 400;
  constexpr std::int32_t HappinessOffset = 100;
  constexpr std::int32_t HappinessRange = 201;
  return {.species = species,
          .stats = {.hp = random.below(MaxHpMp),
                    .mp = random.below(MaxHpMp),
                    .offense = random.below(MaxStat),
                    .defense = random.below(MaxStat),
                    .speed = random.below(MaxStat),
                    .brains = random.below(MaxStat)},
          .weight = random.below(MaxWeight),
          .careMistakes = random.below(MaxCare),
          .discipline = random.below(MaxPercent),
          .happiness = random.below(HappinessRange) - HappinessOffset,
          .tiredness = random.below(MaxPercent),
          .battles = random.below(MaxBattles),
          .learnedMoves = random.below(MaxMoves),
          .evolutionTimer = random.below(MaxHours)};
}

} // namespace dwe::game::evolution
