#include <CoreYaml.hpp>
#include <DigimonTable.hpp>
#include <FileSystem.hpp>
#include <ItemEffectTable.hpp>
#include <ItemTable.hpp>
#include <MapTable.hpp>
#include <RaiseTable.hpp>
#include <TableComposition.hpp>
#include <VirtualFileSystem.hpp>

#include <doctest/doctest.h>

#include <array>
#include <filesystem>
#include <format>
#include <string>
#include <string_view>
#include <vector>

#include "AssetsTestValues.hpp"

using dwe::assets::AssetId;
using dwe::assets::EntrySection;
using dwe::assets::Layer;
using dwe::assets::MemoryFileSystem;
using dwe::assets::PackOrigin;
using dwe::assets::TableComposition;
using dwe::assets::TableContribution;
using dwe::assets::VirtualFileSystem;
using dwe::core::YamlNode;

namespace {

constexpr std::array<EntrySection, 2> FixtureSections{{
    {.section = "rows", .entryKey = "id"},
    {.section = "notes", .entryKey = "digimon", .numbered = false, .ownsIds = false},
}};
constexpr TableComposition FixtureComposition{.sections = FixtureSections};

constexpr std::string_view BaseTable = R"(rows:
- id: "species_a"
  index: 2
  power: 10
- id: "species_c"
  index: 7
  power: 12
notes:
- digimon: "species_a"
  text: "orange"
names:
- "Test species_a"
- "Test species_c"
)";

TableContribution contribution(std::string_view packId, Layer layer, std::string_view yaml) {
  auto document = dwe::core::parseYaml(yaml);
  REQUIRE(document.has_value());
  // The base packs of these tests are the engine's own, as in the game; mods come from elsewhere.
  return {.packId = std::string{packId},
          .layer = layer,
          .origin = layer == Layer::Base ? PackOrigin::Engine : PackOrigin::Mod,
          .file = std::format("{}/data/table.yaml", packId),
          .document = std::move(*document)};
}

YamlNode composed(const std::vector<TableContribution>& contributions) {
  auto table = dwe::assets::composeTable(contributions, FixtureComposition);
  REQUIRE_MESSAGE(table.has_value(), table.error().message);
  return *table;
}

std::string failure(const std::vector<TableContribution>& contributions) {
  auto table = dwe::assets::composeTable(contributions, FixtureComposition);
  REQUIRE_FALSE(table.has_value());
  return table.error().message;
}

YamlNode compositionParsed(std::string_view yaml) {
  auto node = dwe::core::parseYaml(yaml);
  REQUIRE(node.has_value());
  return *node;
}

using dwe::assets::testing::idOf;

void compositionAddPack(MemoryFileSystem& memory, std::string_view id, std::string_view layer,
                        int priority = 0) {
  memory.addFile(
      std::format("packs/{}/pack.yaml", id),
      std::format("id: {}\nversion: 1.0.0\nlayer: {}\npriority: {}\n", id, layer, priority));
}

// Mounts packs as the game would find them: packs/base is the engine's own, any other pack a mod.
VirtualFileSystem compositionMounted(const MemoryFileSystem& memory,
                                     const std::vector<std::filesystem::path>& roots) {
  std::vector<dwe::assets::PackLocation> locations;
  locations.reserve(roots.size());
  for (const std::filesystem::path& root : roots) {
    locations.push_back(
        {.fileSystem = &memory,
         .root = root,
         .fillsGaps = false,
         .origin = root.filename() == "base" ? PackOrigin::Engine : PackOrigin::Mod});
  }
  auto vfs = VirtualFileSystem::mount(locations);
  REQUIRE_MESSAGE(vfs.has_value(), vfs.error().message);
  return std::move(*vfs);
}

} // namespace

TEST_CASE("a table of one pack composes to that pack's table") {
  const YamlNode table = composed({contribution("base", Layer::Base, BaseTable)});
  CHECK(table == compositionParsed(BaseTable));
}

TEST_CASE("a pack's entry replaces the entry with its id in its place and keeps its index") {
  const YamlNode table =
      composed({contribution("base", Layer::Base, BaseTable),
                contribution("tweak", Layer::Mods, "rows:\n- id: species_a\n  power: 99\n")});
  CHECK(table.find("rows")->items().size() == 2);
  CHECK(table.find("rows")->items()[0] == compositionParsed("id: species_a\nindex: 2\npower: 99"));
  CHECK(table.find("rows")->items()[1] == compositionParsed(BaseTable).find("rows")->items()[1]);
  CHECK(*table.find("names") == *compositionParsed(BaseTable).find("names"));
}

TEST_CASE("a pack's new entries go at the end with the next free indices") {
  const YamlNode table = composed(
      {contribution("base", Layer::Base, BaseTable),
       contribution("my_mod", Layer::Mods,
                    "rows:\n- id: my_mod:pebble\n  power: 1\n- id: my_mod:stone\n  power: 2\n")});
  const auto rows = table.find("rows")->items();
  REQUIRE(rows.size() == 4);
  CHECK(rows[2] == compositionParsed("id: my_mod:pebble\nindex: 8\npower: 1"));
  CHECK(rows[3] == compositionParsed("id: my_mod:stone\nindex: 9\npower: 2"));
}

TEST_CASE("a pack that has the whole table with the same entries gives that pack's table") {
  // What an editor that writes the whole table back leaves: every entry, a section changed.
  const std::string whole = std::string{BaseTable}.replace(
      std::string{BaseTable}.find("Test species_c"), 14, "Species C");
  const YamlNode table = composed(
      {contribution("base", Layer::Base, BaseTable), contribution("editor", Layer::Mods, whole)});
  CHECK(table == compositionParsed(whole));
}

TEST_CASE("a section that is no entry list is replaced whole, and a new section is added") {
  const YamlNode table =
      composed({contribution("base", Layer::Base, BaseTable),
                contribution("tweak", Layer::Mods, "names:\n- \"Only\"\nextra: 1\n")});
  CHECK(*table.find("names") == compositionParsed("- Only"));
  CHECK(*table.find("extra") == compositionParsed("1"));
  CHECK(table.entries().back().key == "extra");
}

TEST_CASE("a section keyed by another table's id adds rows for any id, without indices") {
  const YamlNode table = composed(
      {contribution("base", Layer::Base, BaseTable),
       contribution("other", Layer::Mods, "notes:\n- digimon: my_mod:pebble\n  text: grey\n")});
  const auto notes = table.find("notes")->items();
  REQUIRE(notes.size() == 2);
  CHECK(notes[1] == compositionParsed("digimon: my_mod:pebble\ntext: grey"));
}

TEST_CASE("entries compose in stack order, whatever packs come first") {
  const YamlNode table =
      composed({contribution("base", Layer::Base, BaseTable),
                contribution("first", Layer::Mods, "rows:\n- id: first:a\n  power: 1\n"),
                contribution("second", Layer::Mods,
                             "rows:\n- id: second:b\n  power: 2\n- id: first:a\n  power: 3\n")});
  const auto rows = table.find("rows")->items();
  REQUIRE(rows.size() == 4);
  CHECK(rows[2] == compositionParsed("id: first:a\nindex: 8\npower: 3"));
  CHECK(rows[3] == compositionParsed("id: second:b\nindex: 9\npower: 2"));
}

TEST_CASE(
    "a pack outside the base names its new entries in its own namespace and leaves their index out") {
  const auto base = contribution("base", Layer::Base, BaseTable);
  CHECK(failure({base, contribution("my_mod", Layer::Mods, "rows:\n- id: pebble\n  power: 1\n")})
            .contains("'my_mod:<name>'"));
  CHECK(failure(
            {base, contribution("my_mod", Layer::Mods, "rows:\n- id: other:pebble\n  power: 1\n")})
            .contains("namespace is not the pack's id"));
  CHECK(failure({base,
                 contribution("my_mod", Layer::Mods, "rows:\n- id: my_mod:pebble\n  index: 50\n")})
            .contains("leave it out"));
}

TEST_CASE("a mod that declares the base layer has none of the base's rights") {
  const auto base = contribution("base", Layer::Base, BaseTable);
  const auto fakeBase = [](std::string_view yaml) {
    TableContribution modded = contribution("fake_base", Layer::Base, yaml);
    modded.origin = PackOrigin::Mod;
    return modded;
  };
  // No ids without a namespace, no index for a new entry, nor for an entry another mod added.
  CHECK(failure({base, fakeBase("rows:\n- id: pebble\n  power: 1\n")})
            .contains("'fake_base:<name>'"));
  CHECK(failure({base, fakeBase("rows:\n- id: fake_base:pebble\n  index: 50\n")})
            .contains("leave it out"));
  CHECK(failure({base, contribution("my_mod", Layer::Mods, "rows:\n- id: my_mod:pebble\n"),
                 fakeBase("rows:\n- id: my_mod:pebble\n  index: 3\n")})
            .contains("leave it out"));

  // The same through the file system: the pack's origin comes from where it was found, not from its
  // manifest.
  MemoryFileSystem memory;
  compositionAddPack(memory, "base", "base");
  compositionAddPack(memory, "fake_base", "base");
  memory.addFile("packs/base/data/moves.yaml", "rows:\n- id: a\n");
  memory.addFile("packs/fake_base/data/moves.yaml", "rows:\n- id: b\n");
  const VirtualFileSystem vfs = compositionMounted(memory, {"packs/base", "packs/fake_base"});
  const auto table = dwe::assets::readComposedTable(vfs, idOf("data/moves"), FixtureComposition);
  REQUIRE_FALSE(table.has_value());
  CHECK(table.error().message.contains("'fake_base:<name>'"));
}

TEST_CASE(
    "an entry that replaces another keeps its index, and a file lists each id once with its key") {
  const auto base = contribution("base", Layer::Base, BaseTable);
  CHECK(failure({base, contribution("my_mod", Layer::Mods, "rows:\n- id: species_a\n  index: 4\n")})
            .contains("keeps its index"));
  CHECK(failure({base,
                 contribution("my_mod", Layer::Mods, "rows:\n- id: species_a\n- id: species_a\n")})
            .contains("twice"));
  CHECK(failure({base, contribution("my_mod", Layer::Mods, "rows:\n- power: 1\n")})
            .contains("its 'id'"));
  CHECK(failure({base, contribution("my_mod", Layer::Mods, "rows:\n- id: Agum\n")})
            .contains("'Agum'"));
  CHECK(failure({base, contribution("my_mod", Layer::Mods, "- not a table\n")})
            .contains("mapping of sections"));
}

TEST_CASE("the packs' digimon and raise tables compose for the game's readers") {
  MemoryFileSystem memory;
  compositionAddPack(memory, "base", "base");
  compositionAddPack(memory, "my_mod", "mods");
  const std::string row = R"(  name: "{}"
  file_name: "{}"
  bone_count: 1
  radius: 100
  height: 200
  type: 1
  level: 3
  special: [0, null, null]
  drop_item: null
  drop_chance: 0
  moves: [null, null, null, null, null, null, null, null, null, null, null, null, null, null, null, null]
)";
  memory.addFile("packs/base/data/digimon.yaml",
                 "digimon:\n- id: species_a\n  index: 2\n" +
                     std::vformat(row, std::make_format_args("Test species_a", "SPCA")) +
                     "  condition_fx: {node: 3, offset: [90, 20, 0]}\n");
  memory.addFile("packs/my_mod/data/digimon.yaml",
                 "digimon:\n- id: my_mod:pebble\n" +
                     std::vformat(row, std::make_format_args("Pebble", "PEBB")));
  const VirtualFileSystem vfs = compositionMounted(memory, {"packs/base", "packs/my_mod"});
  // A new Digimon comes with its model contract.
  const auto unchecked = dwe::assets::loadDigimonTable(vfs, idOf("data/digimon"));
  REQUIRE_FALSE(unchecked.has_value());
  CHECK(unchecked.error().message.contains("digimon/my_mod/pebble/contract"));
  memory.addFile("packs/my_mod/digimon/my_mod/pebble/contract.yaml", "model: model.glb\n");
  const VirtualFileSystem withContract = compositionMounted(memory, {"packs/base", "packs/my_mod"});

  const auto table = dwe::assets::loadDigimonTable(withContract, idOf("data/digimon"));
  REQUIRE_MESSAGE(table.has_value(), table.error().message);
  REQUIRE(table->digimon.size() == 2);
  CHECK(table->find("species_a")->index == 2);
  CHECK(table->find("my_mod:pebble")->index == 3);
  CHECK(table->find("my_mod:pebble")->name == "Pebble");
  // CONDITION_FX_OFFSETS: the original's species have it, a new one may leave it out.
  REQUIRE(table->find("species_a")->conditionFx);
  CHECK(table->find("species_a")->conditionFx->node == 3);
  CHECK(table->find("species_a")->conditionFx->offset == std::array<std::int32_t, 3>{90, 20, 0});
  CHECK_FALSE(table->find("my_mod:pebble")->conditionFx);
}

TEST_CASE(
    "a pack's item takes an original's icon and names a species; its effect row has no index") {
  MemoryFileSystem memory;
  compositionAddPack(memory, "base", "base");
  compositionAddPack(memory, "my_mod", "mods");
  const std::string row = R"(  name: "{}"
  description: null
  value: 9999
  merit_value: 0
  sorting_value: 4
  item_color: 0
  droppable: 1
  unknown_1e: 0
)";
  memory.addFile("packs/base/data/items.yaml",
                 "items:\n- id: gem_a\n  index: 5\n" +
                     std::vformat(row, std::make_format_args("Gem A")) +
                     "  icon_palette: 10\n- id: plain\n  index: 6\n" +
                     std::vformat(row, std::make_format_args("Plain")));
  memory.addFile("packs/my_mod/data/items.yaml",
                 "items:\n- id: my_mod:gem_b\n" +
                     std::vformat(row, std::make_format_args("Gem B")) +
                     "  icon: gem_a\n  description_species: species_c\n- id: my_mod:dull\n" +
                     std::vformat(row, std::make_format_args("Dull")) + "  icon: plain\n");
  memory.addFile("packs/base/data/item_effects.yaml", R"(item_effects:
- item: "gem_a"
  index: 5
  handler: "evolution"
  healing: null
  evolves_to: "species_a"
  values: null
)");
  memory.addFile("packs/my_mod/data/item_effects.yaml", R"(item_effects:
- item: "my_mod:gem_b"
  handler: "evolution"
  healing: null
  evolves_to: "species_c"
  values: null
)");
  const VirtualFileSystem vfs = compositionMounted(memory, {"packs/base", "packs/my_mod"});

  const auto items = dwe::assets::loadItemTable(vfs);
  REQUIRE_MESSAGE(items.has_value(), items.error().message);
  // An original item with a palette shows the cell of its number; one without has no icon.
  const auto* original = items->find("gem_a");
  REQUIRE(original != nullptr);
  REQUIRE(original->icon());
  CHECK(original->icon()->cell == 5);
  CHECK(original->icon()->palette == 10);
  CHECK_FALSE(items->find("plain")->icon());
  // The pack's item comes after the original range with the original's icon, cell and palette.
  const auto* added = items->find("my_mod:gem_b");
  REQUIRE(added != nullptr);
  CHECK_FALSE(added->originalIndex);
  CHECK(added->index == 7);
  REQUIRE(added->icon());
  CHECK(added->icon()->cell == 5);
  CHECK(added->icon()->palette == 10);
  CHECK(added->descriptionSpecies == std::optional<std::string>{"species_c"});
  // One that names an item without an icon of its own has none.
  CHECK_FALSE(items->find("my_mod:dull")->icon());

  const auto effects = dwe::assets::loadItemEffectTable(vfs);
  REQUIRE_MESSAGE(effects.has_value(), effects.error().message);
  REQUIRE(effects->find("my_mod:gem_b") != nullptr);
  CHECK(effects->find("my_mod:gem_b")->index == -1);
  CHECK(effects->find("my_mod:gem_b")->evolvesTo == std::optional<std::string>{"species_c"});
  CHECK(effects->find("gem_a")->index == 5);
}

TEST_CASE(
    "a table only one pack has is composed too, and read as that pack's file when that changes nothing") {
  MemoryFileSystem memory;
  compositionAddPack(memory, "base", "base");
  memory.addFile("packs/base/data/maps.yaml", "maps: []\n# a comment the composition would drop\n");
  const VirtualFileSystem vfs = compositionMounted(memory, {"packs/base"});
  const auto text =
      dwe::assets::readComposedTable(vfs, idOf("data/maps"), dwe::assets::MapComposition);
  REQUIRE(text.has_value());
  CHECK(*text == "maps: []\n# a comment the composition would drop\n");

  // Entries without their index get one, as the readers need it; a mod alone is checked as any
  // other.
  compositionAddPack(memory, "my_mod", "mods");
  memory.addFile("packs/base/data/moves.yaml", "rows:\n- id: a\n- id: b\n  index: 4\n");
  memory.addFile("packs/my_mod/data/items.yaml", "rows:\n- id: c\n");
  const VirtualFileSystem both = compositionMounted(memory, {"packs/base", "packs/my_mod"});
  const auto numbered =
      dwe::assets::readComposedTable(both, idOf("data/moves"), FixtureComposition);
  REQUIRE(numbered.has_value());
  CHECK(compositionParsed(*numbered) ==
        compositionParsed("rows:\n- id: a\n  index: 0\n- id: b\n  index: 4\n"));
  const auto alone = dwe::assets::readComposedTable(both, idOf("data/items"), FixtureComposition);
  REQUIRE_FALSE(alone.has_value());
  CHECK(alone.error().message.contains("'my_mod:<name>'"));
}

TEST_CASE("two entries of the base never share an index") {
  CHECK(failure({contribution("base", Layer::Base,
                              "rows:\n- id: a\n  index: 3\n- id: b\n  index: 3\n")})
            .contains("which 'a' already has"));
  CHECK(failure({contribution("base", Layer::Base, BaseTable),
                 contribution("more", Layer::Base, "rows:\n- id: c\n  index: 7\n")})
            .contains("which 'species_c' already has"));
}

TEST_CASE("a pack cannot empty an entry list with a null or a scalar") {
  const auto base = contribution("base", Layer::Base, BaseTable);
  CHECK(failure({base, contribution("my_mod", Layer::Mods, "rows: null\n")})
            .contains("'rows' must be a list"));
  CHECK(failure({base, contribution("my_mod", Layer::Mods, "notes: 1\n")})
            .contains("'notes' must be a list"));
}

TEST_CASE(
    "a row keyed by another table keeps the base's index when replaced, and a new row gets none") {
  const YamlNode table = composed(
      {contribution("base", Layer::Base,
                    "notes:\n- digimon: species_a\n  index: 2\n  text: orange\n"),
       contribution(
           "my_mod", Layer::Mods,
           "notes:\n- digimon: species_a\n  text: red\n- digimon: my_mod:pebble\n  text: grey\n")});
  const auto notes = table.find("notes")->items();
  REQUIRE(notes.size() == 2);
  CHECK(notes[0] == compositionParsed("digimon: species_a\nindex: 2\ntext: red"));
  CHECK(notes[1] == compositionParsed("digimon: my_mod:pebble\ntext: grey"));
  CHECK(failure({contribution("my_mod", Layer::Mods, "notes:\n- digimon: x\n  index: 2\n")})
            .contains("leave it out"));
  // A higher pack cannot give an index to a row a lower pack added without one, in either kind of
  // section.
  CHECK(failure(
            {contribution("base", Layer::Base, BaseTable),
             contribution("my_mod", Layer::Mods, "notes:\n- digimon: my_mod:pebble\n"),
             contribution("other", Layer::Mods, "notes:\n- digimon: my_mod:pebble\n  index: 9\n")})
            .contains("leave it out"));
  CHECK(failure({contribution("base", Layer::Base, BaseTable),
                 contribution("my_mod", Layer::Mods, "rows:\n- id: my_mod:pebble\n"),
                 contribution("other", Layer::Mods, "rows:\n- id: my_mod:pebble\n  index: 8\n")})
            .contains("leave it out"));
}

TEST_CASE("two packs keep the toilets their own maps bring") {
  const auto mapNamed = [](std::string_view id, std::string_view points) {
    return std::format("maps:\n- {{id: \"{}\", filename: \"\", images_8bpp: 0, images_4bpp: 0, "
                       "flags: 0, sound_id: 0, fixed_time_of_day: false, has_npcs: false, "
                       "doors: null, toilet: null, loading_name: 0, toilet_points: {}}}\n",
                       id, points);
  };
  MemoryFileSystem memory;
  compositionAddPack(memory, "base", "base");
  memory.addFile("packs/base/data/maps.yaml",
                 "maps: []\ndoors: []\ntoilets: []\nmap_names: []\nlight_updates: []\n");
  compositionAddPack(memory, "one", "mods");
  memory.addFile("packs/one/data/maps.yaml", mapNamed("one:camp", "{x1: 1, z1: 2, x2: 3, z2: 4}"));
  compositionAddPack(memory, "two", "mods");
  memory.addFile("packs/two/data/maps.yaml",
                 mapNamed("two:cellar", "{x1: 5, z1: 6, x2: 7, z2: 8}"));
  const VirtualFileSystem vfs =
      compositionMounted(memory, {"packs/base", "packs/one", "packs/two"});

  const auto table = dwe::assets::loadMapTable(vfs);
  REQUIRE_MESSAGE(table.has_value(), table.error().message);
  const auto* camp = table->find("one:camp");
  const auto* cellar = table->find("two:cellar");
  REQUIRE(camp != nullptr);
  REQUIRE(cellar != nullptr);
  REQUIRE(table->toiletOf(*camp, {}) != nullptr);
  REQUIRE(table->toiletOf(*cellar, {}) != nullptr);
  CHECK(table->toiletOf(*camp, {})->x2 == 3);
  CHECK(table->toiletOf(*cellar, {})->x2 == 7);
}
