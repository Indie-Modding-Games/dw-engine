#include <ScriptLuaReader.hpp>

#include <algorithm>
#include <format>
#include <functional>
#include <initializer_list>
#include <map>
#include <ranges>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "LuaLexer.hpp"
#include "LuaParser.hpp"
#include "LuaPatchReader.hpp"
#include "LuaValues.hpp"

// A module with the patches of its script put in (composeLuaPatches).
namespace dwe::formats::script::lua {

namespace {

// The functions a composed module gives patched sections: routines.patch_<section>.
constexpr std::string_view PatchRoutinePrefix = "patch_";
// The private routines of the n-th patch (from 1): routines.patch<n>_<name>.
constexpr std::string_view PrivateRoutinePrefix = "patch";
// What a module a script only patches give starts with, as the emitter's modules do.
constexpr std::string_view ModulePrelude = "local story <const> = story\n"
                                           "local ENDED <const> = story.ENDED\n"
                                           "local PLAYER <const> = story.PLAYER\n"
                                           "local PARTNER <const> = story.PARTNER\n"
                                           "\n"
                                           "local routines = {}\n"
                                           "\n";

using RoutineNames = std::map<std::string, std::string, std::less<>>;
using SectionTable = std::vector<std::pair<std::uint16_t, std::string>>;
// Each section's patch: the last one that gives it.
using Winners = std::map<std::uint16_t, std::pair<const LuaPatch*, const LuaPatchSection*>>;

std::size_t newlines(std::string_view text) {
  return static_cast<std::size_t>(std::ranges::count(text, '\n'));
}

// A patch's code with each routines.<name> it gives a new name renamed.
std::string renamed(std::string_view code, const RoutineNames& names) {
  const auto tokens = tokenize(code);
  if (!tokens || names.empty()) {
    return std::string{code};
  }
  std::string result;
  std::size_t copied = 0;
  for (std::size_t index = 0; index + 2 < tokens->size(); ++index) {
    const Token& table = (*tokens)[index];
    const Token& name = (*tokens)[index + 2];
    const bool field = index > 0 && (*tokens)[index - 1].text == ".";
    if (table.kind != TokenKind::Name || table.text != RoutinesTable || field ||
        (*tokens)[index + 1].text != "." || name.kind != TokenKind::Name) {
      continue;
    }
    if (const auto found = names.find(name.text); found != names.end()) {
      result += code.substr(copied, name.begin - copied);
      result += found->second;
      copied = name.end;
    }
  }
  result += code.substr(copied);
  return result;
}

Winners winnersOf(std::span<const LuaPatch> patches, std::uint16_t script,
                  std::vector<LuaPatchSection> LuaPatch::* tier) {
  Winners winners;
  for (const LuaPatch& patch : patches) {
    if (patch.script != script) {
      continue;
    }
    for (const LuaPatchSection& section : patch.*tier) {
      winners.insert_or_assign(section.id, std::pair{&patch, &section});
    }
  }
  return winners;
}

// What the patches go into: the module's code up to its returned table, the routines' names it
// takes and its sections, in its order, by their routine.
struct ModuleBase {
  std::string code;
  std::set<std::string, std::less<>> taken;
  SectionTable table;
};

core::Result<const LuaExpression*> sectionsOf(const LuaBlock& chunk) {
  const LuaExpression* sections = nullptr;
  if (!chunk.empty() && chunk.back().kind == LuaStatement::Kind::Return) {
    sections = returnedSections(valueOf(chunk.back()));
  }
  if (sections == nullptr) {
    return core::fail(
        std::format("line {}: the module does not return {{ script = <id>, sections = {{ ... }} }}",
                    chunk.empty() ? 1 : chunk.back().line));
  }
  return sections;
}

core::Result<void> readBase(const LuaBlock& chunk, ModuleBase& base) {
  const auto sections = sectionsOf(chunk);
  if (!sections) {
    return std::unexpected{sections.error()};
  }
  for (const LuaStatement& statement : chunk) {
    if (statement.kind == LuaStatement::Kind::Function &&
        statement.name.starts_with(std::string{RoutinesTable} + ".")) {
      base.taken.insert(statement.name.substr(RoutinesTable.size() + 1));
    }
  }
  for (std::size_t index = 0; index < (*sections)->keys.size(); ++index) {
    const auto id = (*sections)->keys[index].index;
    const LuaExpression& value = (*sections)->operands[index];
    if (!id || !std::in_range<std::uint16_t>(*id) || value.kind != LuaExpression::Kind::Field ||
        value.object != RoutinesTable) {
      return core::fail(
          std::format("line {}: a section that is not [<id>] = routines.<name>", value.line));
    }
    base.table.emplace_back(static_cast<std::uint16_t>(*id), value.text);
  }
  return {};
}

core::Result<ModuleBase> moduleBase(std::optional<std::string_view> module) {
  ModuleBase base;
  if (!module) {
    base.code = std::string{ModulePrelude};
    return base;
  }
  auto tokens = tokenize(*module);
  if (!tokens) {
    return std::unexpected{tokens.error()};
  }
  // The module's returned table names no function, so the last `return` is the module's own.
  const auto returned = std::ranges::find_if(std::views::reverse(*tokens), [](const Token& token) {
    return token.kind == TokenKind::Name && token.text == "return";
  });
  if (returned == std::ranges::rend(*tokens)) {
    return core::fail("line 1: the module does not return { script = <id>, sections = { ... } }");
  }
  const std::size_t returnBegin = returned->begin;
  auto chunk = Parser{std::move(*tokens)}.chunk();
  if (!chunk) {
    return std::unexpected{chunk.error()};
  }
  if (auto read = readBase(*chunk, base); !read) {
    return std::unexpected{read.error()};
  }
  base.code = std::string{module->substr(0, returnBegin)};
  return base;
}

// Writes the composed module: the base's code, then the patches' functions, then its table.
class ComposedWriter {
public:
  explicit ComposedWriter(ModuleBase base)
      : taken_(std::move(base.taken)), table_(std::move(base.table)) {
    result_.code = std::move(base.code);
    if (!result_.code.empty() && result_.code.back() != '\n') {
      result_.code += '\n';
    }
  }

  // The private routines of each patch that wins a section, under names of the composed module's.
  void addPrivateRoutines(std::span<const LuaPatch> patches,
                          std::initializer_list<const Winners*> tiers) {
    for (std::size_t index = 0; index < patches.size(); ++index) {
      const LuaPatch& patch = patches[index];
      const bool wins = std::ranges::any_of(tiers, [&patch](const Winners* winners) {
        return std::ranges::any_of(
            *winners, [&patch](const auto& winner) { return winner.second.first == &patch; });
      });
      if (!wins || patch.routines.empty()) {
        continue;
      }
      RoutineNames& names = privateNames_[&patch];
      for (const LuaPatchRoutine& routine : patch.routines) {
        names.emplace(routine.name, unique(std::format("{}{}_{}", PrivateRoutinePrefix, index + 1,
                                                       routine.name)));
      }
      for (const LuaPatchRoutine& routine : patch.routines) {
        addFunction(names.at(routine.name), renamed(routine.body, names), patch.name, routine.line,
                    routine.parameters);
      }
    }
  }

  core::Result<void> addSections(const Winners& winners, std::uint16_t script) {
    for (const auto& [id, winner] : winners) {
      const auto& [patch, section] = winner;
      const auto entry =
          std::ranges::find(table_, id, &std::pair<std::uint16_t, std::string>::first);
      if (section->pieces.size() > 1 && entry == table_.end()) {
        return core::fail(std::format("{}:{}: section {:#06x} calls the original, which script {} "
                                      "does not have",
                                      patch->name, section->line, id, script));
      }
      const RoutineNames& names = privateNames_[patch];
      std::string body = renamed(section->pieces.front(), names);
      for (std::size_t piece = 1; piece < section->pieces.size(); ++piece) {
        body += std::format("{}.{}(){}", RoutinesTable, entry->second,
                            renamed(section->pieces[piece], names));
      }
      const std::string routine = unique(std::format("{}{:04x}", PatchRoutinePrefix, id));
      addFunction(routine, body, patch->name, section->line);
      if (entry != table_.end()) {
        entry->second = routine;
      } else {
        table_.emplace_back(id, routine);
      }
    }
    return {};
  }

  ComposedLuaModule finish(std::uint16_t script) {
    result_.code += std::format("\nreturn {{\n  script = {},\n  sections = {{\n", script);
    for (const auto& [id, routine] : table_) {
      result_.code += std::format("    [{:#06x}] = {}.{},\n", id, RoutinesTable, routine);
    }
    result_.code += "  },\n}\n";
    return std::move(result_);
  }

private:
  std::string unique(std::string name) {
    while (taken_.contains(name)) {
      name += '_';
    }
    taken_.insert(name);
    return name;
  }

  void addFunction(std::string_view routine, std::string_view body, const std::string& patch,
                   std::size_t patchLine, std::span<const std::string> parameters = {}) {
    std::string list;
    for (const std::string& parameter : parameters) {
      list += (list.empty() ? "" : ", ") + parameter;
    }
    const std::size_t first = newlines(result_.code) + 1;
    result_.patchLines.push_back(
        {.first = first, .last = first + newlines(body), .patch = patch, .patchLine = patchLine});
    result_.code += std::format("function {}.{}({}){} end\n", RoutinesTable, routine, list, body);
  }

  ComposedLuaModule result_;
  std::set<std::string, std::less<>> taken_;
  SectionTable table_;
  std::map<const LuaPatch*, RoutineNames> privateNames_;
};

} // namespace

} // namespace dwe::formats::script::lua

namespace dwe::formats::script {

std::string ComposedLuaModule::located(std::string_view message) const {
  const auto at = lua::errorLine(message);
  if (!at) {
    return std::string{message};
  }
  for (const PatchLines& lines : patchLines) {
    if (at->first >= lines.first && at->first <= lines.last) {
      return std::format("{}:{}: {}", lines.patch, lines.patchLine + (at->first - lines.first),
                         at->second);
    }
  }
  return std::string{message};
}

core::Result<ComposedLuaModule> composeLuaPatches(std::optional<std::string_view> module,
                                                  std::uint16_t script,
                                                  std::span<const LuaPatch> patches) {
  const lua::Winners rewrites = lua::winnersOf(patches, script, &LuaPatch::rewrites);
  const lua::Winners winners = lua::winnersOf(patches, script, &LuaPatch::sections);
  auto base = lua::moduleBase(module);
  if (!base) {
    return std::unexpected{base.error()};
  }
  lua::ComposedWriter writer{std::move(*base)};
  writer.addPrivateRoutines(patches, {&rewrites, &winners});
  for (const lua::Winners* tier : {&rewrites, &winners}) {
    if (auto added = writer.addSections(*tier, script); !added) {
      return std::unexpected{added.error()};
    }
  }
  return writer.finish(script);
}

} // namespace dwe::formats::script
