#include <CoreYaml.hpp>
#include <Ruleset.hpp>
#include <RulesetPatches.hpp>
#include <RulesetSectionFile.hpp>

#include <doctest/doctest.h>

#include <ostream>
#include <string>
#include <string_view>

#include "ruleset_fixture.hpp"

namespace dwe::ruleset {
namespace {

using testing::errorOf;

core::YamlNode yaml(std::string_view text) {
  auto node = core::parseYaml(text);
  REQUIRE_MESSAGE(node.has_value(), errorOf(node));
  return *node;
}

std::string text(const core::YamlNode& node) {
  auto emitted = core::emitYaml(node);
  REQUIRE_MESSAGE(emitted.has_value(), errorOf(emitted));
  return *emitted;
}

constexpr std::string_view Moves = R"(moves:
- id: "base:fire"
  name: "Fire"
  power: 10
  learn_chances: [10, 20, 30]
- id: "base:ice"
  name: "Ice"
  power: 12
  learn_chances: [5, 5, 5]
)";

constexpr std::string_view Patched = R"(id: patched
name: Patched
version: 1.0.0
extends: small
sections: []
section_patches: [care]
table_patches: [moves]
)";

testing::FixturePacks patchedPacks() {
  testing::FixturePacks packs;
  packs.files.addFile("base/data/moves.yaml", std::string{Moves});
  packs.files.addFile("rules/rules/patched/ruleset.yaml", std::string{Patched});
  packs.files.addFile("rules/rules/patched/section_patches/care.yaml",
                      "hunger:\n  window_minutes: 30\n");
  packs.files.addFile("rules/rules/patched/table_patches/moves.yaml",
                      "moves:\n- id: base:ice\n  learn_chances: [8, 8, 8]\n");
  return packs;
}

} // namespace

TEST_CASE("a merge changes a mapping key by key and keyed lists item by item") {
  const core::YamlNode base = yaml(R"(a: 1
b: { c: 2, d: 3 }
list: [1, 2]
places:
  - { id: x, cost: 1, gains: [1, 2] }
  - { id: y, cost: 2 }
)");
  const core::YamlNode patch = yaml(R"(b: { d: 4 }
list: [9]
places:
  - { id: y, cost: 5 }
  - { id: z, cost: 6 }
e: new
)");
  CHECK(mergeYaml(base, patch) == yaml(R"(a: 1
b: { c: 2, d: 4 }
list: [9]
places:
  - { id: x, cost: 1, gains: [1, 2] }
  - { id: y, cost: 5 }
  - { id: z, cost: 6 }
e: new
)"));
}

TEST_CASE("a list without a shared unique key is replaced whole") {
  const core::YamlNode base = yaml("sites: [{ map: a, n: 1 }, { map: a, n: 2 }]\n");
  const core::YamlNode patch = yaml("sites: [{ map: a, n: 3 }]\n");
  CHECK(mergeYaml(base, patch) == patch);
  CHECK(mergeYaml(yaml("sites: [{ map: a, n: 1 }, { map: b, n: 2 }]\n"),
                  yaml("sites: [{ map: b, n: 5 }]\n")) ==
        yaml("sites: [{ map: a, n: 1 }, { map: b, n: 5 }]\n"));
}

TEST_CASE("a section patch changes the section its chain gives and cannot be saved over it") {
  testing::FixturePacks packs = patchedPacks();
  auto ruleset = loadRuleset(packs.mount(), "patched");
  REQUIRE_MESSAGE(ruleset.has_value(), errorOf(ruleset));
  const Section* care = ruleset->section("care");
  REQUIRE(care != nullptr);
  CHECK(care->patched);
  CHECK(care->node == yaml("hunger:\n  window_minutes: 30\nselection: original\n"));
  CHECK(care->file.contains("section_patches/care.yaml"));
  CHECK(errorOf(saveSection(*packs.vfs, *care)).contains("patched"));
}

TEST_CASE("a table patch changes the fields of the entries it names") {
  testing::FixturePacks packs = patchedPacks();
  const assets::VirtualFileSystem& vfs = packs.mount();
  auto ruleset = loadRuleset(vfs, "patched");
  REQUIRE_MESSAGE(ruleset.has_value(), errorOf(ruleset));
  CHECK(ruleset->tablePatches("moves").size() == 1);
  CHECK(ruleset->tablePatches("items").empty());
  auto table = readRulesetTableText(vfs, *ruleset, "moves");
  REQUIRE_MESSAGE(table.has_value(), errorOf(table));
  const core::YamlNode moves = yaml(table->text);
  const core::YamlNode* ice = findValue(moves, "moves.1");
  REQUIRE(ice != nullptr);
  CHECK(text(*ice->find("learn_chances")) == text(yaml("[8, 8, 8]")));
  CHECK(ice->find("power")->text() == "12");
  CHECK(findValue(moves, "moves.0.learn_chances.0")->text() == "10");
  auto small = loadRuleset(vfs, "small");
  REQUIRE(small.has_value());
  auto plain = readRulesetTableText(vfs, *small, "moves");
  REQUIRE(plain.has_value());
  CHECK(findValue(yaml(plain->text), "moves.1.learn_chances.0")->text() == "5");
}

TEST_CASE("the chain's table patches apply farthest first") {
  testing::FixturePacks packs = patchedPacks();
  packs.files.addFile("rules/rules/nearer/ruleset.yaml",
                      "id: nearer\nname: Nearer\nversion: 1.0.0\nextends: patched\nsections: []\n"
                      "table_patches: [moves]\n");
  packs.files.addFile("rules/rules/nearer/table_patches/moves.yaml",
                      "moves:\n- id: base:ice\n  power: 99\n");
  const assets::VirtualFileSystem& vfs = packs.mount();
  auto ruleset = loadRuleset(vfs, "nearer");
  REQUIRE_MESSAGE(ruleset.has_value(), errorOf(ruleset));
  auto table = readRulesetTableText(vfs, *ruleset, "moves");
  REQUIRE_MESSAGE(table.has_value(), errorOf(table));
  const core::YamlNode moves = yaml(table->text);
  CHECK(findValue(moves, "moves.1.power")->text() == "99");
  CHECK(findValue(moves, "moves.1.learn_chances.0")->text() == "8");
}

namespace {

// The error reading the moves table with this patch.
std::string movesPatchError(std::string_view patch) {
  testing::FixturePacks packs = patchedPacks();
  packs.files.addFile("rules/rules/patched/table_patches/moves.yaml", std::string{patch});
  const assets::VirtualFileSystem& vfs = packs.mount();
  auto ruleset = loadRuleset(vfs, "patched");
  REQUIRE(ruleset.has_value());
  return errorOf(readRulesetTableText(vfs, *ruleset, "moves"));
}

} // namespace

TEST_CASE("a bad patch is refused") {
  SUBCASE("an entry the table does not have") {
    CHECK(movesPatchError("moves:\n- id: wind\n  power: 1\n").contains("no entry 'wind'"));
  }
  SUBCASE("a row that changes the index") {
    CHECK(movesPatchError("moves:\n- id: base:ice\n  index: 4\n").contains("index"));
  }
  SUBCASE("a role without patches") {
    testing::FixturePacks packs = patchedPacks();
    packs.files.addFile("rules/rules/patched/ruleset.yaml",
                        "id: patched\nname: P\nversion: 1.0.0\nextends: small\nsections: []\n"
                        "table_patches: [evolution]\n");
    CHECK(errorOf(loadRuleset(packs.mount(), "patched")).contains("tables take patches"));
  }
  SUBCASE("a section the chain does not define") {
    testing::FixturePacks packs = patchedPacks();
    packs.files.addFile("rules/rules/patched/ruleset.yaml",
                        "id: patched\nname: P\nversion: 1.0.0\nextends: small\nsections: []\n"
                        "section_patches: [battle]\n");
    packs.files.addFile("rules/rules/patched/section_patches/battle.yaml", "a: 1\n");
    CHECK(errorOf(loadRuleset(packs.mount(), "patched")).contains("no ruleset of the chain"));
  }
  SUBCASE("a section both defined and patched") {
    testing::FixturePacks packs = patchedPacks();
    packs.files.addFile("rules/rules/patched/ruleset.yaml",
                        "id: patched\nname: P\nversion: 1.0.0\nextends: small\nsections: [care]\n"
                        "section_patches: [care]\n");
    packs.files.addFile("rules/rules/patched/care.yaml", std::string{testing::Care});
    CHECK(errorOf(loadRuleset(packs.mount(), "patched")).contains("listed twice"));
  }
}

} // namespace dwe::ruleset
