#include <ScriptLuaEmitter.hpp>

#include <yaml/yaml_values.hpp>

#include <cstddef>
#include <cstdint>
#include <format>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <utility>

#include "script/LuaEmitStatements.hpp"
#include "script/LuaEmitText.hpp"

namespace dwe::formats::script {

namespace {

using lua_emit::hex4;
using lua_emit::routineName;

std::string_view fallbackNote(FallbackReason reason) {
  switch (reason) {
  case FallbackReason::Irreducible:
    return ", a state machine: a loop with two ways in";
  case FallbackReason::NestedExit:
    return ", a state machine: a jump out of two loops";
  case FallbackReason::Duplication:
    return ", a state machine: too much shared code to copy";
  }
  return {};
}

std::string describe(const StructuredRoutine& routine) {
  std::string kind;
  switch (routine.kind) {
  case RoutineKind::Section:
    kind = std::format("section 0x{}", hex4(routine.section));
    break;
  case RoutineKind::Subroutine:
    kind = "subroutine";
    break;
  case RoutineKind::SharedTail:
    kind = "shared tail";
    break;
  }
  if (routine.fallback) {
    kind += fallbackNote(*routine.fallback);
  }
  return kind;
}

class ModuleWriter {
public:
  ModuleWriter(const ScriptListing& listing, const StructuredScript& script,
               const LuaModuleName& name)
      : listing_(&listing), script_(&script), name_(&name),
        statements_(listing, script, name, out_) {}

  core::Result<LuaModule> write() {
    out_.line(std::format("{}{}: script {}, from {}", core::story_modules::HeaderPrefix,
                          LuaEmitterVersion, name_->script, name_->source));
    out_.line("local story <const> = story");
    out_.line("local ENDED <const> = story.ENDED");
    out_.line("local PLAYER <const> = story.PLAYER");
    out_.line("local PARTNER <const> = story.PARTNER");
    out_.line("");
    out_.line("local routines = {}");
    std::set<std::size_t> written;
    if (auto routines = writeRoutines(written); !routines) {
      return std::unexpected{std::move(routines.error())};
    }
    out_.line("");
    out_.line("return {");
    out_.indent();
    out_.line(std::format("script = {},", name_->script));
    out_.line("sections = {");
    out_.indent();
    if (auto sections = writeSections(written); !sections) {
      return std::unexpected{std::move(sections.error())};
    }
    out_.outdent();
    out_.line("},");
    out_.outdent();
    out_.line("}");
    return out_.finish();
  }

private:
  // Each routine once, as a function of `routines`.
  core::Result<void> writeRoutines(std::set<std::size_t>& written) {
    for (const StructuredRoutine& routine : script_->routines) {
      if (!written.insert(routine.instruction).second) {
        continue;
      }
      if (routine.instruction >= listing_->instructions.size()) {
        return core::fail(
            std::format("routine at instruction {} is not in the listing", routine.instruction));
      }
      const std::uint32_t offset = listing_->instructions[routine.instruction].offset;
      out_.line("");
      out_.line(std::format("-- {}", describe(routine)));
      out_.line(std::format("function {}()", routineName(offset)), offset);
      out_.indent();
      statements_.writeList(routine.body);
      out_.outdent();
      out_.line("end");
    }
    return {};
  }

  // getScriptSection takes the first entry of the table with the id, so a later one with the same
  // id is never run by it; a Lua table would keep the last.
  core::Result<void> writeSections(const std::set<std::size_t>& written) {
    std::map<std::uint16_t, std::uint32_t> firstEntry;
    for (const ListingSection& section : listing_->sections) {
      const auto index = listing_->indexAt(section.entry);
      if (!index || !written.contains(*index)) {
        return core::fail(std::format("section {:#06x} has no routine", section.id));
      }
      if (const auto [first, added] = firstEntry.try_emplace(section.id, section.entry); !added) {
        out_.line(std::format("-- [0x{}] = {}: the game runs the one at 0x{} instead",
                              hex4(section.id), routineName(section.entry), hex4(first->second)));
        continue;
      }
      out_.line(std::format("[0x{}] = {},", hex4(section.id), routineName(section.entry)));
    }
    return {};
  }

  const ScriptListing* listing_;
  const StructuredScript* script_;
  const LuaModuleName* name_;
  lua_emit::LuaEmitText out_;
  lua_emit::LuaEmitStatements statements_;
};

} // namespace

std::string luaTextKey(std::string_view textSource, std::uint32_t offset) {
  return std::format("{}.text.{}", textSource, hex4(offset));
}

core::Result<LuaModule> emitLuaModule(const ScriptListing& listing, const StructuredScript& script,
                                      const LuaModuleName& name) {
  return ModuleWriter{listing, script, name}.write();
}

core::Result<LuaModule> convertScriptToLua(const ScriptListing& listing,
                                           const LuaModuleName& name) {
  const auto script = structureScript(listing);
  if (!script) {
    return std::unexpected{script.error()};
  }
  return emitLuaModule(listing, *script, name);
}

core::YamlNode luaLinesToYaml(const LuaModule& module) {
  core::YamlNode lines = core::YamlNode::mapping();
  for (const LuaLine& line : module.lines) {
    lines.set(std::to_string(line.line),
              core::YamlNode::scalar(std::format("{:#06x}", line.offset)));
  }
  return lines;
}

core::YamlNode luaTextsToYaml(const LuaModule& module) {
  core::YamlNode texts = core::YamlNode::mapping();
  for (const LuaText& text : module.texts) {
    texts.set(std::format("text.{}", hex4(text.offset)), yaml::quoted(text.text));
  }
  return texts;
}

} // namespace dwe::formats::script
