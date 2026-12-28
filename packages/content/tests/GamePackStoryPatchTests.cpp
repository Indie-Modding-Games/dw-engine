#include <ScriptLuaReader.hpp>

#include <doctest/doctest.h>

#include <algorithm>
#include <filesystem>
#include <format>
#include <string>
#include <vector>

#include "PackChecks.hpp"

using dwe::content::testing::readText;
namespace script = dwe::formats::script;

namespace {

// A module with the sections a patch wraps, each ending at once.
std::string moduleFor(const script::LuaPatch& patch) {
  std::string sections;
  for (const script::LuaPatchSection& section : patch.sections) {
    sections += std::format("[{}] = routines.stub, ", section.id);
  }
  return std::format("local story <const> = story\nlocal ENDED <const> = story.ENDED\n"
                     "local PLAYER <const> = story.PLAYER\nlocal PARTNER <const> = story.PARTNER\n"
                     "local routines = {{}}\nfunction routines.stub()\n  return ENDED\nend\n"
                     "return {{ script = {}, sections = {{ {} }} }}\n",
                     patch.script, sections);
}

} // namespace

TEST_CASE("dwx script-warps can read every story patch of the game's pack") {
  std::vector<std::filesystem::path> files;
  for (const auto& entry : std::filesystem::directory_iterator{
           std::filesystem::path{DWE_GAME_PACK} / "story" / "patches"}) {
    files.push_back(entry.path());
  }
  std::ranges::sort(files);
  REQUIRE_FALSE(files.empty());
  for (const std::filesystem::path& file : files) {
    CAPTURE(file.filename().string());
    const auto patch = script::readLuaPatch(readText(file), file.filename().string());
    REQUIRE_MESSAGE(patch.has_value(), (patch ? std::string{} : patch.error().message));
    const std::vector<script::LuaPatch> patches{*patch};
    const auto module = script::composeLuaPatches(moduleFor(*patch), patch->script, patches);
    REQUIRE_MESSAGE(module.has_value(), (module ? std::string{} : module.error().message));
    const auto listing = script::readLuaModule(module->code);
    CHECK_MESSAGE(listing.has_value(),
                  (listing ? std::string{} : module->located(listing.error().message)));
  }
}
