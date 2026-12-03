#include <CommandId.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <regex>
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

bool isConstant(std::string_view constant) {
  return std::ranges::any_of(CommandNames,
                             [&](std::string_view name) { return pascalCase(name) == constant; });
}

std::string readText(const std::filesystem::path& path) {
  std::ifstream stream{path, std::ios::binary};
  return {std::istreambuf_iterator<char>{stream}, std::istreambuf_iterator<char>{}};
}

} // namespace

TEST_CASE("every commands.<Name> the game's documents send is a command of the contract") {
  const std::regex constant{R"(\bcommands\.([A-Za-z0-9]+))"};
  const std::filesystem::path ui = std::filesystem::path{DWE_GAME_PACK} / "ui";
  int found = 0;
  for (const auto& entry : std::filesystem::recursive_directory_iterator{ui}) {
    if (entry.path().extension() != ".lua" || entry.path().filename() == "commands.lua") {
      continue;
    }
    const std::string text = readText(entry.path());
    for (std::sregex_iterator match{text.begin(), text.end(), constant};
         match != std::sregex_iterator{}; ++match) {
      ++found;
      CHECK_MESSAGE(isConstant((*match)[1].str()),
                    std::format("{} sends commands.{}, which contract.yaml lacks",
                                entry.path().string(), (*match)[1].str()));
    }
  }
  CHECK(found > 0);
}

} // namespace dwe::contract
