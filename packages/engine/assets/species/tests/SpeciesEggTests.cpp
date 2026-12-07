#include <AssetsImage.hpp>
#include <CoreAssert.hpp>
#include <DigimonTable.hpp>
#include <SpeciesCatalog.hpp>
#include <SpeciesEgg.hpp>
#include <SpeciesFolder.hpp>
#include <SpeciesLoadReport.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <string>
#include <string_view>
#include <vector>

#include "SpeciesMount.hpp"

namespace dwe::species {

namespace {

using test_support::TempFolder;

constexpr std::string_view Hatch = "to:\n  - species: sample.chick\n";

// An egg with no model: its species.yaml, its name and the baby it hatches into.
void writeEgg(const TempFolder& root, std::string_view id, std::string_view hatch,
              std::string_view extra = "shell: 1\n") {
  const std::filesystem::path folder{id};
  root.write(folder / "species.yaml",
             std::format("format: 1\nid: {}\nlevel: 0\nstats: {{hp: 90, mp: 110, offense: 10, "
                         "defense: 11, speed: 9, brains: 10}}\n{}",
                         id, extra));
  root.write(folder / "text/en.yaml", "name: \"An egg\"\n");
  if (!hatch.empty()) {
    root.write(folder / "evolution.yaml", hatch);
  }
}

// A level 1 species with a model.
void writeBaby(const TempFolder& root, std::string_view id) {
  test::writeSpecies(root, id);
  root.write(std::filesystem::path{id} / "species.yaml",
             std::format("format: 1\nid: {}\nlevel: 1\n", id));
}

void writeSkin(const TempFolder& root, std::string_view id, std::uint32_t width,
               std::uint32_t height) {
  const assets::Image image{width, height, std::vector<std::byte>(std::size_t{width} * height * 4)};
  const auto png = assets::encodePng(image);
  DWE_ASSERT(png.has_value());
  root.write(std::filesystem::path{id} / EggSkinFile,
             {reinterpret_cast<const char*>(png->data()), png->size()});
}

std::string failureOf(const TempFolder& root, std::string_view id) {
  const assets::DiskFileSystem disk;
  const auto folder = SpeciesFolder::read(disk, root.path() / id);
  return folder ? std::string{} : folder.error().message;
}

} // namespace

TEST_CASE("species.md eggs: a level 0 folder is an egg with no model, its hatch and a skin") {
  const TempFolder root;
  writeEgg(root, "sample.egg", Hatch);
  const assets::DiskFileSystem disk;
  const auto folder = SpeciesFolder::read(disk, root.path() / "sample.egg");
  REQUIRE_MESSAGE(folder, folder.error().message);
  CHECK(folder->definition().egg());
  CHECK(folder->definition().shell == 1);
  CHECK(folder->definition().stats.hp == 90);
  const auto hatch = hatchOf(folder->definition(), folder->edges());
  REQUIRE_MESSAGE(hatch, hatch.error().message);
  CHECK(*hatch == "sample:chick");

  writeEgg(root, "sample.skinned", Hatch, "");
  writeSkin(root, "sample.skinned", EggSkinWidth, EggSkinHeight);
  const auto skinned = SpeciesFolder::read(disk, root.path() / "sample.skinned");
  REQUIRE_MESSAGE(skinned, skinned.error().message);
  CHECK(skinned->has(EggSkinFile));
  CHECK_FALSE(skinned->definition().shell.has_value());

  writeEgg(root, "sample.modelled", Hatch);
  root.write("sample.modelled/model.glb", test::ModelBytes);
  CHECK(failureOf(root, "sample.modelled").contains("model.glb: an egg has none"));
  writeEgg(root, "sample.wide", Hatch);
  writeSkin(root, "sample.wide", EggSkinWidth * 2, EggSkinHeight);
  CHECK(failureOf(root, "sample.wide").contains("egg.png: 256x64, it must be 128x64"));
  writeEgg(root, "sample.fake", Hatch);
  root.write("sample.fake/egg.png", "not a png");
  CHECK(failureOf(root, "sample.fake").starts_with("egg.png: "));
}

TEST_CASE("species.md eggs: an egg names one baby and asks for nothing; only an egg has a shell") {
  const TempFolder root;
  writeEgg(root, "sample.none", "");
  CHECK(failureOf(root, "sample.none").contains("evolution.yaml: an egg has one `to:` edge"));
  writeEgg(root, "sample.two", "to:\n  - species: sample.chick\n  - species: species_a\n");
  CHECK(failureOf(root, "sample.two").contains("an egg has one `to:` edge"));
  writeEgg(root, "sample.from", "from:\n  - species: species_a\n");
  CHECK(failureOf(root, "sample.from").contains("an egg has one `to:` edge"));
  writeEgg(root, "sample.asks", "to:\n  - species: sample.chick\n    requires: { weight: 5 }\n");
  CHECK(failureOf(root, "sample.asks").contains("an egg hatches with no `requires`"));
  writeEgg(root, "sample.shell", Hatch, "shell: 4\n");
  CHECK(failureOf(root, "sample.shell").contains("the shell goes from 0 to 3"));
  test::writeSpecies(root, "sample.rookie", {}, "shell: 0\n");
  CHECK(failureOf(root, "sample.rookie").contains("only an egg (level 0) has a shell"));
  writeBaby(root, "sample.nomodel");
  std::filesystem::remove(root.path() / "sample.nomodel/model.glb");
  CHECK(failureOf(root, "sample.nomodel").contains("model.glb is missing"));
}

TEST_CASE("species.md eggs: the catalog offers eggs whose baby is installed, notes the rest") {
  const TempFolder folder;
  writeEgg(folder, "sample.egg", Hatch);
  writeBaby(folder, "sample.chick");
  writeEgg(folder, "sample.lost", "to:\n  - species: gone.away\n");
  writeEgg(folder, "sample.grown", "to:\n  - species: species_b\n");
  const test::SpeciesMount mount{folder};
  REQUIRE_MESSAGE(mount.files, mount.error);
  for (const SpeciesLeftOut& left : mount.packs->leftOut()) {
    MESSAGE(left.folder, ": ", left.reason);
  }
  CHECK(mount.packs->leftOut().empty());
  const auto catalog = SpeciesCatalog::read(*mount.files);
  REQUIRE_MESSAGE(catalog, catalog.error().message);
  CHECK(catalog->edges().empty());

  const auto digimon =
      assets::loadDigimonTable(*mount.files, *assets::AssetId::parse("data/digimon"));
  REQUIRE_MESSAGE(digimon, digimon.error().message);
  CHECK(digimon->find("sample:egg") == nullptr);
  REQUIRE(digimon->find("sample:chick") != nullptr);

  const EggSelection eggs = installedEggs(*catalog, *digimon);
  REQUIRE(eggs.eggs.size() == 1);
  CHECK(eggs.eggs.front()->definition.id.str() == "sample.egg");
  CHECK(eggs.eggs.front()->hatch == "sample:chick");
  REQUIRE(eggs.leftOut.size() == 2);
  CHECK(std::ranges::all_of(eggs.leftOut, [](const CatalogNote& note) {
    return note.kind == CatalogNoteKind::Disabled;
  }));

  const std::vector<CatalogNote> notes = speciesLoadNotes(*mount.packs, *mount.files);
  const auto lost = std::ranges::find(notes, std::string{"sample:lost"}, &CatalogNote::what);
  REQUIRE(lost != notes.end());
  CHECK(lost->kind == CatalogNoteKind::Disabled);
  CHECK(lost->why == "it hatches into gone:away, which is no installed baby");
  CHECK(std::ranges::contains(notes, std::string{"sample:grown"}, &CatalogNote::what));
}

TEST_CASE("species.md eggs: the egg box holds eight eggs; the ones after them are left out") {
  const TempFolder folder;
  writeBaby(folder, "sample.chick");
  for (std::size_t egg = 0; egg <= MaxEggs; ++egg) {
    writeEgg(folder, std::format("sample.egg_{}", egg), Hatch);
  }
  const test::SpeciesMount mount{folder};
  REQUIRE_MESSAGE(mount.files, mount.error);
  const auto catalog = SpeciesCatalog::read(*mount.files);
  REQUIRE_MESSAGE(catalog, catalog.error().message);
  const auto digimon =
      assets::loadDigimonTable(*mount.files, *assets::AssetId::parse("data/digimon"));
  REQUIRE_MESSAGE(digimon, digimon.error().message);

  const EggSelection eggs = installedEggs(*catalog, *digimon);
  CHECK(eggs.eggs.size() == MaxEggs);
  REQUIRE(eggs.leftOut.size() == 1);
  CHECK(eggs.leftOut.front().what == "sample:egg_8");
  CHECK(eggs.leftOut.front().why == "the egg box is full: it holds 8 eggs");
}

} // namespace dwe::species
