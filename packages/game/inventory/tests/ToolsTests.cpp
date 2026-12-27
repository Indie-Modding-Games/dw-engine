#include <CoreYaml.hpp>
#include <FileSystem.hpp>
#include <InventoryTools.hpp>

#include <doctest/doctest.h>

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

using namespace dwe::game::inventory;

namespace {

dwe::core::Result<ToolRules> parsedTools(std::string_view text) {
  auto node = dwe::core::parseYaml(text);
  REQUIRE(node);
  return parseToolRules(
      {.name = "player_tools", .owner = "test", .file = "player_tools.yaml", .node = *node});
}

ToolRules packTools() {
  const auto bytes = dwe::assets::DiskFileSystem{}.readFile(
      std::filesystem::path{DWE_GAME_PACK} / "rules" / "original" / "player_tools.yaml");
  REQUIRE(bytes);
  auto rules = parsedTools({reinterpret_cast<const char*>(bytes->data()), bytes->size()});
  REQUIRE_MESSAGE(rules, (rules ? std::string{} : rules.error().message));
  return *rules;
}

std::vector<std::string> ids(const std::vector<ToolSlot>& slots) {
  std::vector<std::string> out;
  for (const ToolSlot& slot : slots) {
    out.push_back(slot.rule->id);
  }
  return out;
}

} // namespace

TEST_CASE("the pack's tools: the two rods, the poop kit, the bigger bags, the key items") {
  const ToolRules rules = packTools();
  REQUIRE(rules.tools.size() == 7);
  CHECK(rules.tools[0].trigger == 45);
  CHECK(rules.tools[1].trigger == 46);
  CHECK(rules.tools[2].item == "game:poop_kit");
  CHECK(rules.tools[2].option == "poop_cleanup");
  CHECK(rules.tools[2].gauge == "poop_bag");
  CHECK(toolForItem(rules, "game:poop_kit") == &rules.tools[2]);
  CHECK(toolForItem(rules, "port_potty") == nullptr);
  CHECK(toolForItem(rules, "blue_flute") == &rules.tools[5]);
  CHECK(toolForItem(rules, "mansion_key") == &rules.tools[6]);
}

TEST_CASE("the kit takes the third slot while its option is on and leaves it off") {
  const ToolRules rules = packTools();
  const TriggerSet oldRod = [](std::int32_t trigger) { return trigger == 45; };
  ToolBox box;
  const auto on = toolSlots(rules, box, oldRod, [](std::string_view) { return true; });
  CHECK(ids(on) == std::vector<std::string>{"old_rod", "amazing_rod", "poop_kit"});
  CHECK(on[0].owned);
  CHECK_FALSE(on[1].owned);
  CHECK_FALSE(on[2].owned);
  box.held.insert("poop_kit");
  CHECK(toolSlots(rules, box, oldRod, [](std::string_view) { return true; })[2].owned);
  const auto off = toolSlots(rules, box, oldRod, [](std::string_view) { return false; });
  CHECK(ids(off) == std::vector<std::string>{"old_rod", "amazing_rod"});
}

TEST_CASE("an owned-only tool takes a slot once its trigger is set") {
  const ToolRules rules = packTools();
  const auto all = toolSlots(
      rules, {}, [](std::int32_t) { return true; }, [](std::string_view) { return true; });
  CHECK(ids(all) == std::vector<std::string>{"old_rod", "amazing_rod", "poop_kit", "player_item_2",
                                             "player_item_3"});
}

TEST_CASE("without the section the original's four boxes are the tools") {
  const ToolRules rules = originalToolRules();
  REQUIRE(rules.tools.size() == 4);
  CHECK(rules.tools[3].trigger == 48);
  CHECK(rules.tools[3].sprite == "player-item-3");
  CHECK(toolSlots(rules, {}, {}, {}).size() == 4);
}

TEST_CASE("a tool needs an owner, a known shown and a unique id") {
  CHECK(parsedTools("tools:\n  - {id: a, trigger: 1}\n  - {id: b, item: x, shown: owned}\n"));
  CHECK_FALSE(parsedTools("tools:\n  - {id: a}\n"));
  CHECK_FALSE(parsedTools("tools:\n  - {id: a, trigger: 1, shown: sometimes}\n"));
  CHECK_FALSE(parsedTools("tools:\n  - {id: a, trigger: 1}\n  - {id: a, trigger: 2}\n"));
  CHECK_FALSE(parsedTools("tools:\n  - {id: a, trigger: 1, colour: red}\n"));
}
