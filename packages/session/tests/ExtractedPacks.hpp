#pragma once

#include <CatalogCache.hpp>
#include <FileSystem.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <filesystem>
#include <iterator>
#include <utility>
#include <vector>

#include "session_fixture.hpp"

// The user's extracted content mounted as the game mounts it, for the tests that run only when
// DWE_CONTENT names a content folder (packages/tooling/dev.sh mounts it).
namespace dwe::session::testing {

// A pack the engine ships, at `root` of `files`.
inline assets::PackLocation enginePack(const assets::FileSystem& files,
                                       std::filesystem::path root) {
  return {.fileSystem = &files,
          .root = std::move(root),
          .fillsGaps = false,
          .origin = assets::PackOrigin::Engine};
}

// The extracted base pack under `content` and the game pack, both on `disk`, then `more`, with the
// disc species' tables the game makes from their folders.
inline assets::VirtualFileSystem mountExtracted(const assets::DiskFileSystem& disk,
                                                const std::filesystem::path& content,
                                                std::vector<assets::PackLocation> more = {}) {
  std::vector<assets::PackLocation> locations{enginePack(disk, content / "base"),
                                              enginePack(disk, DWE_GAME_PACK)};
  locations.insert(locations.end(), std::make_move_iterator(more.begin()),
                   std::make_move_iterator(more.end()));
  const auto species = assets::addCatalogPack(locations);
  REQUIRE_MESSAGE(species.has_value(), errorOf(species));
  auto files = assets::VirtualFileSystem::mount(locations);
  REQUIRE_MESSAGE(files.has_value(), errorOf(files));
  return std::move(*files);
}

} // namespace dwe::session::testing
