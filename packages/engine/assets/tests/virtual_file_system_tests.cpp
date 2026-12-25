#include <TempFolder.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <filesystem>
#include <format>
#include <string>
#include <string_view>
#include <vector>

#include "AssetsTestValues.hpp"

using dwe::assets::AssetId;
using dwe::assets::DiskFileSystem;
using dwe::assets::FoundPack;
using dwe::assets::MemoryFileSystem;
using dwe::assets::VirtualFileSystem;
using dwe::test_support::TempFolder;

namespace {

using dwe::assets::testing::idOf;
using dwe::assets::testing::mountedPacks;
using dwe::assets::testing::textOf;

// Adds packs/<id>/pack.yaml with the given layer, priority and extra manifest lines.
void vfsAddPack(MemoryFileSystem& memory, std::string_view id, std::string_view layer,
                int priority = 0, std::string_view extra = "") {
  memory.addFile(std::format("packs/{}/pack.yaml", id),
                 std::format("id: {}\nversion: 1.2.0\nlayer: {}\npriority: {}\n{}", id, layer,
                             priority, extra));
}

std::string mountError(const MemoryFileSystem& memory,
                       const std::vector<std::filesystem::path>& roots) {
  const auto vfs = VirtualFileSystem::mount(memory, roots);
  REQUIRE_FALSE(vfs.has_value());
  return vfs.error().message;
}

std::vector<std::string> packOrder(const VirtualFileSystem& vfs) {
  std::vector<std::string> ids;
  ids.reserve(vfs.packs().size());
  for (const auto& pack : vfs.packs()) {
    ids.push_back(pack.manifest.id);
  }
  return ids;
}

std::vector<std::string> textsOf(const std::vector<AssetId>& ids) {
  std::vector<std::string> texts;
  texts.reserve(ids.size());
  for (const AssetId& id : ids) {
    texts.push_back(id.str());
  }
  return texts;
}

} // namespace

TEST_CASE("higher layers override assets by id and new ids are added") {
  MemoryFileSystem memory;
  vfsAddPack(memory, "base", "base");
  memory.addFile("packs/base/digimon/agumon/model.gltf", "base model");
  memory.addFile("packs/base/map/start/background.png", "base background");
  vfsAddPack(memory, "hd", "remaster", 0, "dependencies:\n- {id: base, min_version: 1.0.0}\n");
  memory.addFile("packs/hd/map/start/background.ktx2", "hd background");
  vfsAddPack(memory, "story", "mods");
  memory.addFile("packs/story/digimon/newcomer/model.gltf", "new model");

  const VirtualFileSystem vfs = mountedPacks(memory, {"packs/story", "packs/base", "packs/hd"});
  CHECK(packOrder(vfs) == std::vector<std::string>{"base", "hd", "story"});
  CHECK(textsOf(vfs.ids()) == std::vector<std::string>{"digimon/agumon/model",
                                                       "digimon/newcomer/model",
                                                       "map/start/background"});

  const auto* background = vfs.resolve(idOf("map/start/background"));
  REQUIRE(background != nullptr);
  CHECK(background->packId == "hd");
  CHECK(background->file == std::filesystem::path{"packs/hd/map/start/background.ktx2"});
  CHECK(textOf(*vfs.read(idOf("map/start/background"))) == "hd background");
  CHECK(textOf(*vfs.read(idOf("digimon/agumon/model"))) == "base model");
  CHECK(textOf(*vfs.read(idOf("digimon/newcomer/model"))) == "new model");

  CHECK(textsOf(vfs.overriddenIds()) == std::vector<std::string>{"map/start/background"});
  const auto sources = vfs.sources(idOf("map/start/background"));
  REQUIRE(sources.size() == 2);
  CHECK(sources[0].packId == "base");
  CHECK(sources[1].packId == "hd");
}

TEST_CASE("unknown assets are reported") {
  MemoryFileSystem memory;
  vfsAddPack(memory, "base", "base");
  const VirtualFileSystem vfs = mountedPacks(memory, {"packs/base"});
  CHECK(vfs.ids().empty());
  CHECK(vfs.resolve(idOf("map/x")) == nullptr);
  CHECK(vfs.sources(idOf("map/x")).empty());
  CHECK(vfs.read(idOf("map/x")).error().message == "no pack has the asset 'map/x'");
}

TEST_CASE("a stack without a pack drops its files and the packs that need it, and stays apart") {
  MemoryFileSystem memory;
  vfsAddPack(memory, "base", "base");
  memory.addFile("packs/base/data/items.yaml", "base items");
  vfsAddPack(memory, "far", "mods");
  memory.addFile("packs/far/data/items.yaml", "far items");
  memory.addFile("packs/far/map/far/isle/data.yaml", "isle");
  vfsAddPack(memory, "far_extra", "mods", 5, "dependencies:\n- {id: far, min_version: 1.0.0}\n");
  memory.addFile("packs/far_extra/data/items.yaml", "extra items");
  vfsAddPack(memory, "near", "mods", 1);
  memory.addFile("packs/near/data/items.yaml", "near items");
  VirtualFileSystem vfs =
      mountedPacks(memory, {"packs/base", "packs/far", "packs/far_extra", "packs/near"});

  const VirtualFileSystem kept = vfs.without(std::vector<std::string>{"far", "unknown"});
  CHECK(packOrder(kept) == std::vector<std::string>{"base", "near"});
  CHECK(textsOf(kept.ids()) == std::vector<std::string>{"data/items"});
  CHECK(textOf(*kept.read(idOf("data/items"))) == "near items");
  CHECK(kept.sources(idOf("data/items")).size() == 2);

  CHECK(packOrder(vfs) == std::vector<std::string>{"base", "far", "near", "far_extra"});
  CHECK(textOf(*vfs.read(idOf("data/items"))) == "extra items");
  CHECK(vfs.resolve(idOf("map/far/isle/data")) != nullptr);

  vfs = vfs.without({});
  CHECK(packOrder(vfs).size() == 4);
  CHECK(textOf(*kept.read(idOf("data/items"))) == "near items");
}

TEST_CASE("a rescan sees the files added to and removed from the mounted packs") {
  MemoryFileSystem memory;
  vfsAddPack(memory, "base", "base");
  memory.addFile("packs/base/map/start/data.yaml", "base map");
  vfsAddPack(memory, "edits", "mods");
  VirtualFileSystem vfs = mountedPacks(memory, {"packs/base", "packs/edits"});

  memory.addFile("packs/edits/map/start/data.yaml", "edited map");
  memory.addFile("packs/edits/map/added/data.yaml", "new map");
  CHECK(textOf(*vfs.read(idOf("map/start/data"))) == "base map");
  CHECK(vfs.resolve(idOf("map/added/data")) == nullptr);

  REQUIRE(vfs.rescan().has_value());
  CHECK(packOrder(vfs) == std::vector<std::string>{"base", "edits"});
  CHECK(textOf(*vfs.read(idOf("map/start/data"))) == "edited map");
  CHECK(textOf(*vfs.read(idOf("map/added/data"))) == "new map");
  CHECK(vfs.sources(idOf("map/start/data")).size() == 2);

  memory.removeFile("packs/edits/map/start/data.yaml");
  REQUIRE(vfs.rescan().has_value());
  CHECK(textOf(*vfs.read(idOf("map/start/data"))) == "base map");

  // A file that gives no valid id fails the rescan and leaves the last listing.
  memory.addFile("packs/edits/map/Bad Name/data.yaml", "broken");
  CHECK_FALSE(vfs.rescan().has_value());
  CHECK(textOf(*vfs.read(idOf("map/added/data"))) == "new map");
}

TEST_CASE("packs of one layer stack by priority, then dependencies, then id") {
  MemoryFileSystem memory;
  vfsAddPack(memory, "zeta", "mods");
  vfsAddPack(memory, "alpha", "mods", 0, "dependencies:\n- {id: zeta, min_version: 1.0.0}\n");
  vfsAddPack(memory, "beta", "mods");
  vfsAddPack(memory, "low", "mods", -1);
  vfsAddPack(memory, "high", "mods", 5);
  // Priority comes first: a dependency with a higher priority stays above the pack that needs it.
  vfsAddPack(memory, "needs_high", "mods", 1, "dependencies:\n- {id: high, min_version: 1.0.0}\n");
  vfsAddPack(memory, "settings", "user", -10);

  const VirtualFileSystem vfs =
      mountedPacks(memory, {"packs/settings", "packs/high", "packs/beta", "packs/alpha",
                            "packs/needs_high", "packs/zeta", "packs/low"});
  CHECK(packOrder(vfs) ==
        std::vector<std::string>{"low", "beta", "zeta", "alpha", "needs_high", "high", "settings"});
}

TEST_CASE("the same packs always give the same stack") {
  MemoryFileSystem memory;
  for (const char* id : {"c", "a", "b"}) {
    vfsAddPack(memory, id, "mods");
    memory.addFile(std::format("packs/{}/shared.png", id), id);
  }
  const VirtualFileSystem first = mountedPacks(memory, {"packs/a", "packs/b", "packs/c"});
  const VirtualFileSystem second = mountedPacks(memory, {"packs/c", "packs/a", "packs/b"});
  CHECK(packOrder(first) == std::vector<std::string>{"a", "b", "c"});
  CHECK(packOrder(second) == packOrder(first));
  CHECK(textOf(*first.read(idOf("shared"))) == "c");
}

TEST_CASE("dependencies must be mounted, recent enough, below and without cycles") {
  MemoryFileSystem memory;
  vfsAddPack(memory, "base", "base");
  vfsAddPack(memory, "needs_missing", "mods", 0,
             "dependencies:\n- {id: missing, min_version: 1.0.0}\n");
  vfsAddPack(memory, "needs_newer", "mods", 0, "dependencies:\n- {id: base, min_version: 1.3.0}\n");
  vfsAddPack(memory, "mod", "mods");
  vfsAddPack(memory, "needs_mod", "remaster", 0,
             "dependencies:\n- {id: mod, min_version: 1.0.0}\n");
  vfsAddPack(memory, "one", "mods", 0, "dependencies:\n- {id: two, min_version: 1.0.0}\n");
  vfsAddPack(memory, "two", "mods", 3, "dependencies:\n- {id: three, min_version: 1.0.0}\n");
  vfsAddPack(memory, "three", "mods", 0, "dependencies:\n- {id: one, min_version: 1.0.0}\n");

  CHECK(mountError(memory, {"packs/needs_missing"}) ==
        "pack 'needs_missing' needs pack 'missing', which is not mounted");
  CHECK(mountError(memory, {"packs/base", "packs/needs_newer"}) ==
        "pack 'needs_newer' needs 'base' 1.3.0 or newer, but 1.2.0 is mounted");
  CHECK(mountError(memory, {"packs/mod", "packs/needs_mod"}) ==
        "pack 'needs_mod' (remaster) cannot depend on 'mod', which is in the higher layer mods");
  CHECK(mountError(memory, {"packs/three", "packs/two", "packs/one"}) ==
        "dependency cycle: one -> two -> three -> one");
}

TEST_CASE("mounting reports bad packs") {
  MemoryFileSystem memory;
  vfsAddPack(memory, "base", "base");
  memory.addFile("packs/copy/pack.yaml", "id: base\nversion: 1.0.0\nlayer: base\n");
  memory.addFile("packs/no_manifest/a.png", "");
  memory.addFile("packs/bad_manifest/pack.yaml", "id: bad\nversion: 1\nlayer: base\n");
  vfsAddPack(memory, "ambiguous", "mods");
  memory.addFile("packs/ambiguous/digimon/x/model.gltf", "");
  memory.addFile("packs/ambiguous/digimon/x/model.glb", "");
  vfsAddPack(memory, "bad_name", "mods");
  memory.addFile("packs/bad_name/Map/a.png", "");

  CHECK(mountError(memory, {"packs/base", "packs/copy"}) ==
        "pack 'base' is mounted twice: from 'packs/base' and 'packs/copy'");
  CHECK(mountError(memory, {"packs/no_manifest"}) ==
        "cannot read 'packs/no_manifest/pack.yaml': it does not exist");
  CHECK(mountError(memory, {"packs/bad_manifest"}) ==
        "packs/bad_manifest/pack.yaml: line 2, column 10: version '1' is not MAJOR.MINOR.PATCH");
  CHECK(mountError(memory, {"packs/ambiguous"}) ==
        "pack 'ambiguous': 'digimon/x/model.glb' and "
        "'digimon/x/model.gltf' both give the asset id 'digimon/x/model'");
  CHECK(mountError(memory, {"packs/bad_name"}) ==
        "pack 'bad_name': file 'Map/a.png': asset id 'Map/a' may only use a-z, 0-9, '_' and '/'");
}

TEST_CASE("packs mount from disk") {
  const TempFolder folder;
  folder.write("base/pack.yaml", "id: base\nversion: 1.0.0\nlayer: base\n");
  folder.write("base/map/start/background.png", "base");
  folder.write("base/map/start/collision.yaml", "cells: []\n");
  folder.write("hd/pack.yaml", "id: hd\nversion: 0.1.0\nlayer: remaster\n");
  folder.write("hd/map/start/background.png", "hd");

  const DiskFileSystem disk;
  const std::vector<std::filesystem::path> roots{folder.path() / "hd", folder.path() / "base"};
  const auto vfs = VirtualFileSystem::mount(disk, roots);
  REQUIRE_MESSAGE(vfs.has_value(), vfs.error().message);
  CHECK(textOf(*vfs->read(idOf("map/start/background"))) == "hd");
  CHECK(textOf(*vfs->read(idOf("map/start/collision"))) == "cells: []\n");
  CHECK(vfs->resolve(idOf("map/start/collision"))->file ==
        folder.path() / "base" / "map/start/collision.yaml");
}

TEST_CASE("packs are found in a content folder or as the folder itself") {
  MemoryFileSystem memory;
  vfsAddPack(memory, "base", "base");
  vfsAddPack(memory, "hd", "remaster");
  memory.addFile("packs/notes/readme.txt", "not a pack");
  memory.addFile("packs/deep/inside/pack.yaml", "too deep to count");

  const auto content = dwe::assets::findPacks(memory, "packs");
  REQUIRE(content.has_value());
  CHECK(content->packs ==
        std::vector{FoundPack{.path = "packs/base", .kind = FoundPack::Kind::Folder},
                    FoundPack{.path = "packs/hd", .kind = FoundPack::Kind::Folder}});
  CHECK(content->hidden.empty());

  const auto single = dwe::assets::findPacks(memory, "packs/base");
  REQUIRE(single.has_value());
  CHECK(single->packs ==
        std::vector{FoundPack{.path = "packs/base", .kind = FoundPack::Kind::Folder}});

  const auto none = dwe::assets::findPacks(memory, "packs/notes");
  REQUIRE(none.has_value());
  CHECK(none->packs.empty());

  CHECK_FALSE(dwe::assets::findPacks(memory, "missing").has_value());
}

TEST_CASE(
    ".pak archives are found next to folder packs, and a folder wins over the archive with its name") {
  MemoryFileSystem memory;
  vfsAddPack(memory, "base", "base");
  vfsAddPack(memory, "hd", "remaster");
  memory.addFile("packs/music.pak", "an archive");
  memory.addFile("packs/hd.pak", "the archive built from hd/");
  memory.addFile("packs/.pak", "no name");
  memory.addFile("packs/base.pak.txt", "not an archive");
  memory.addFile("packs/notes/old.pak", "too deep to count");

  const auto content = dwe::assets::findPacks(memory, "packs");
  REQUIRE(content.has_value());
  CHECK(content->packs ==
        std::vector{FoundPack{.path = "packs/base", .kind = FoundPack::Kind::Folder},
                    FoundPack{.path = "packs/hd", .kind = FoundPack::Kind::Folder},
                    FoundPack{.path = "packs/music.pak", .kind = FoundPack::Kind::Archive}});
  CHECK(content->hidden == std::vector<std::filesystem::path>{"packs/hd.pak"});

  // A pack folder is the only pack, even with archives in it.
  memory.addFile("packs/base/extra.pak", "an asset of base");
  const auto single = dwe::assets::findPacks(memory, "packs/base");
  REQUIRE(single.has_value());
  CHECK(single->packs ==
        std::vector{FoundPack{.path = "packs/base", .kind = FoundPack::Kind::Folder}});
  CHECK(single->hidden.empty());
}

TEST_CASE("a pack that fills gaps stacks under every other pack, whatever its layer and priority") {
  MemoryFileSystem memory;
  vfsAddPack(memory, "base", "base");
  memory.addFile("packs/base/data/table.yaml", "base");
  vfsAddPack(memory, "story", "mods");
  memory.addFile("packs/story/data/story.yaml", "story");
  vfsAddPack(memory, "dev", "user", 99);
  memory.addFile("packs/dev/data/table.yaml", "dev");
  memory.addFile("packs/dev/data/story.yaml", "dev");
  memory.addFile("packs/dev/data/only_dev.yaml", "dev");
  const std::vector<dwe::assets::PackLocation> locations{
      {.fileSystem = &memory, .root = "packs/base", .fillsGaps = false},
      {.fileSystem = &memory, .root = "packs/story", .fillsGaps = false},
      {.fileSystem = &memory, .root = "packs/dev", .fillsGaps = true}};
  auto vfs = VirtualFileSystem::mount(locations);
  REQUIRE_MESSAGE(vfs.has_value(), vfs.error().message);
  CHECK(packOrder(*vfs) == std::vector<std::string>{"dev", "base", "story"});
  CHECK(vfs->resolve(idOf("data/table"))->packId == "base");
  CHECK(vfs->resolve(idOf("data/story"))->packId == "story");
  CHECK(vfs->resolve(idOf("data/only_dev"))->packId == "dev");
  CHECK(vfs->packs().front().fillsGaps);
}

TEST_CASE("a pack with finished pictures asks for the API of the engines that know them") {
  const auto pack = [](std::string_view api, std::string_view pictures) {
    MemoryFileSystem memory;
    memory.addFile("far/pack.yaml", std::format("id: far\nversion: 1.0.0\nlayer: mods\n{}", api));
    if (!pictures.empty()) {
      memory.addFile("far/data/map_pictures.yaml", pictures);
    }
    return dwe::assets::readPackManifest({.fileSystem = &memory, .root = "far"});
  };
  const auto finished = pack("api: \"1.9\"\n", "finished: true\n");
  REQUIRE_MESSAGE(finished.has_value(), finished.error().message);
  CHECK(finished->finishedPictures);
  CHECK_FALSE(pack("", "").value().finishedPictures);
  CHECK_FALSE(pack("", "finished: false\n").value().finishedPictures);
  for (const std::string_view api : {"", "api: \"1.x\"\n", "api: \"1.8\"\n"}) {
    const auto old = pack(api, "finished: true\n");
    REQUIRE_FALSE(old.has_value());
    CHECK(old.error().message ==
          "far/data/map_pictures.yaml: finished pictures need 'api: \"1.9\"' or a later one in "
          "pack.yaml");
  }
  CHECK_FALSE(pack("api: \"1.9\"\n", "finished: maybe\n").has_value());
}
