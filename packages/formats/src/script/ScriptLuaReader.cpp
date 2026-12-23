#include <ScriptLuaReader.hpp>

#include <charconv>
#include <format>
#include <string>
#include <utility>
#include <vector>

#include "LuaCallWriter.hpp"
#include "LuaLexer.hpp"
#include "LuaLifter.hpp"
#include "LuaParser.hpp"
#include "LuaPatchReader.hpp"

// The reader's entry points: a module's line map, a module and a patch. The lexer, the parser and
// the lifter (Lua*.cpp beside this file) do the reading.
namespace dwe::formats::script {

namespace {

// An error of the reader on a patch, "line N: ..." as "<patch>:N: ...".
std::string inPatch(std::string_view patch, std::string_view message) {
  if (const auto located = lua::errorLine(message)) {
    return std::format("{}:{}: {}", patch, located->first, located->second);
  }
  return std::format("{}: {}", patch, message);
}

} // namespace

core::Result<LuaLineMap> readLuaLineMap(const core::YamlNode& lines) {
  if (!lines.isMapping()) {
    return core::fail("a line map is a mapping of line numbers to offsets");
  }
  LuaLineMap map;
  for (const core::YamlEntry& entry : lines.entries()) {
    std::size_t line = 0;
    const std::string& key = entry.key;
    const auto [keyEnd, keyError] = std::from_chars(key.data(), key.data() + key.size(), line);
    const std::string_view text =
        entry.value.isScalar() ? std::string_view{entry.value.text()} : std::string_view{};
    const bool hex = text.starts_with("0x") || text.starts_with("0X");
    const std::string_view digits = hex ? text.substr(2) : text;
    std::uint32_t offset = 0;
    const auto [valueEnd, valueError] =
        std::from_chars(digits.data(), digits.data() + digits.size(), offset,
                        hex ? lua::HexBase : lua::DecimalBase);
    if (keyError != std::errc{} || keyEnd != key.data() + key.size() || line == 0 ||
        valueError != std::errc{} || valueEnd != digits.data() + digits.size() || digits.empty()) {
      return core::fail(
          std::format("line map entry {}: {} is not a line and an offset", key, text));
    }
    map.emplace(line, offset);
  }
  return map;
}

core::Result<LuaListing> readLuaModule(std::string_view code, const LuaLineMap* lines,
                                       std::span<const std::string> species,
                                       std::span<const std::string> maps,
                                       std::span<const std::string> items) {
  const lua::ModuleNumbers numbers{.species = species, .maps = maps, .items = items};
  auto tokens = lua::tokenize(code);
  if (!tokens) {
    return std::unexpected{tokens.error()};
  }
  auto chunk = lua::Parser{std::move(*tokens)}.chunk();
  if (!chunk) {
    return std::unexpected{chunk.error()};
  }
  lua::LiftErrors errors;
  lua::CallWriter{errors}.write(*chunk);
  if (errors.failed()) {
    return core::fail(*errors.error);
  }
  if (lines == nullptr) {
    return lua::Lifter{*chunk, nullptr, numbers}.lift();
  }
  lua::Lifter mapped{*chunk, lines, numbers};
  auto result = mapped.lift();
  if (!result || !mapped.inconsistency()) {
    return result;
  }
  lua::Lifter numbered{*chunk, nullptr, numbers};
  auto fallback = numbered.lift();
  if (fallback) {
    fallback->lineMapProblem = *mapped.inconsistency();
  }
  return fallback;
}

core::Result<LuaPatch> readLuaPatch(std::string_view code, std::string name) {
  LuaPatch patch{
      .name = std::move(name), .script = 0, .sections = {}, .rewrites = {}, .routines = {}};
  auto tokens = lua::tokenize(code);
  if (!tokens) {
    return core::fail(inPatch(patch.name, tokens.error().message));
  }
  lua::PatchReader reader{code, std::move(*tokens), patch};
  if (auto read = reader.read(); !read) {
    return std::unexpected{read.error()};
  }
  // The module has none of the patch's named numbers: its code gets the numbers themselves.
  for (std::vector<LuaPatchSection>* tier : {&patch.sections, &patch.rewrites}) {
    for (LuaPatchSection& section : *tier) {
      for (std::string& piece : section.pieces) {
        piece = lua::withConstants(piece, reader.constants());
      }
    }
  }
  for (LuaPatchRoutine& routine : patch.routines) {
    // A parameter hides the number of its name.
    lua::NamedNumbers seen = reader.constants();
    for (const std::string& parameter : routine.parameters) {
      seen.erase(parameter);
    }
    routine.body = lua::withConstants(routine.body, seen);
  }
  return patch;
}

} // namespace dwe::formats::script
