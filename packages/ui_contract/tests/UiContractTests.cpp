#include <CommandId.hpp>
#include <NativeUiContract.hpp>
#include <OptionId.hpp>
#include <UiContract.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <set>
#include <string>
#include <string_view>

namespace dwe::contract {

TEST_CASE("every command of the contract has one CommandId, sorted by name") {
  std::set<std::string_view> commands;
  for (const ui::UiContractEntry& entry : gameUiContract()) {
    if (entry.kind == ui::UiContractKind::Command) {
      commands.insert(entry.name);
    }
  }
  CHECK(commands.size() == CommandNames.size());
  CHECK(std::ranges::is_sorted(CommandNames));
  for (const std::string_view name : commands) {
    const auto id = commandIdOf(name);
    REQUIRE_MESSAGE(id.has_value(), std::string{name});
    CHECK(commandName(*id) == name);
  }
}

TEST_CASE("every option of the contract has one OptionId, sorted by name, and no CommandId") {
  std::set<std::string_view> options;
  for (const ui::UiContractEntry& entry : gameUiContract()) {
    if (entry.kind == ui::UiContractKind::Option) {
      options.insert(entry.name);
    }
  }
  CHECK(options.size() == OptionNames.size());
  CHECK(std::ranges::is_sorted(OptionNames));
  for (const std::string_view name : options) {
    const auto id = optionIdOf(name);
    REQUIRE_MESSAGE(id.has_value(), std::string{name});
    CHECK(optionName(*id) == name);
    CHECK_FALSE_MESSAGE(commandIdOf(name).has_value(), std::string{name});
  }
  CHECK(optionIdOf("vsync") == OptionId::Vsync);
  CHECK_FALSE(optionIdOf("bird_action").has_value());
}

TEST_CASE("a name outside the contract has no CommandId") {
  CHECK_FALSE(commandIdOf("no_such_command").has_value());
  CHECK_FALSE(commandIdOf("").has_value());
  CHECK(commandIdOf("bird_action") == CommandId::BirdAction);
}

TEST_CASE("declaresName finds a name of a kind on any screen") {
  CHECK(declaresName(ui::UiContractKind::Command, "bird_action"));
  CHECK_FALSE(declaresName(ui::UiContractKind::Setting, "bird_action"));
  CHECK_FALSE(declaresName(ui::UiContractKind::Command, "no_such_command"));
}

TEST_CASE("the game's contract starts with the engine's own Lua API") {
  const auto contract = gameUiContract();
  const auto native = ui::nativeUiContract();
  REQUIRE(contract.size() > native.size());
  CHECK(contract.front().name == native.front().name);
  CHECK(contract[native.size()].screen == "hud");
}

} // namespace dwe::contract
