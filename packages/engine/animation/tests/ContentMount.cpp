#include "ContentMount.hpp"

#include <TestSupportUserAssets.hpp>

#include <doctest/doctest.h>

namespace dwe::animation::fixtures {

std::optional<Content> mountedContent(bool withGamePack) {
  const std::optional<std::filesystem::path> content = dwe::test_support::userContent();
  if (!content) {
    return std::nullopt;
  }
  auto disk = std::make_unique<assets::DiskFileSystem>();
  auto packs = assets::findPacks(*disk, *content);
  REQUIRE(packs.has_value());
  if (withGamePack) {
    packs->packs.push_back({.path = DWE_GAME_PACK_DIR, .kind = assets::FoundPack::Kind::Folder});
  }
  const auto opened = assets::openPacks(*disk, packs->packs, assets::PackOrigin::Engine);
  REQUIRE(opened.has_value());
  auto vfs = assets::VirtualFileSystem::mount(opened->locations);
  REQUIRE(vfs.has_value());
  return Content{.folder = *content,
                 .disk = std::move(disk),
                 .vfs = std::make_unique<assets::VirtualFileSystem>(std::move(*vfs))};
}

} // namespace dwe::animation::fixtures
