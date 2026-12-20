#include <CommandId.hpp>
#include <OptionId.hpp>
#include <TestSupportUiPacks.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <format>
#include <fstream>
#include <regex>
#include <span>
#include <sstream>
#include <string>
#include <string_view>

namespace dwe::contract {
namespace {

// bird_action -> BirdAction, as the generator names the Lua constants and the CommandId values.
std::string pascalCase(std::string_view name) {
  std::string out;
  bool upper = true;
  for (const char letter : name) {
    if (letter == '_' || letter == '.') {
      upper = true;
      continue;
    }
    out += upper ? static_cast<char>(std::toupper(static_cast<unsigned char>(letter))) : letter;
    upper = false;
  }
  return out;
}

bool isConstant(std::span<const std::string_view> names, std::string_view constant) {
  return std::ranges::any_of(names,
                             [&](std::string_view name) { return pascalCase(name) == constant; });
}

std::string readText(const std::filesystem::path& path) {
  std::ostringstream text;
  text << std::ifstream{path, std::ios::binary}.rdbuf();
  return text.str();
}

// How many times the game's documents use <table>.<Name>; each Name must be one of the names'
// constants.
int checkConstants(std::string_view table, std::span<const std::string_view> names) {
  const std::regex constant{std::format(R"(\b{}\.([A-Za-z0-9]+))", table)};
  int found = 0;
  for (const std::filesystem::path& ui :
       {std::filesystem::path{DWE_GAME_PACK} / "ui", test_support::classicUiPack() / "ui"}) {
    for (const auto& entry : std::filesystem::recursive_directory_iterator{ui}) {
      if (entry.path().extension() != ".lua" || entry.path().filename() == "commands.lua") {
        continue;
      }
      const std::string text = readText(entry.path());
      for (std::sregex_iterator match{text.begin(), text.end(), constant};
           match != std::sregex_iterator{}; ++match) {
        ++found;
        CHECK_MESSAGE(isConstant(names, (*match)[1].str()),
                      std::format("{} uses {}.{}, which contract.yaml lacks", entry.path().string(),
                                  table, (*match)[1].str()));
      }
    }
  }
  return found;
}

} // namespace

TEST_CASE("every commands.<Name> the game's documents send is a command of the contract") {
  CHECK(checkConstants("commands", CommandNames) > 0);
}

TEST_CASE("every option_ids.<Name> the game's documents send is an option of the contract") {
  checkConstants("option_ids", OptionNames);
}

} // namespace dwe::contract
