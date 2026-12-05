#include "script_extractors.hpp"

#include <CoreYaml.hpp>
#include <MapFile.hpp>
#include <NewGameStats.hpp>
#include <ScriptDisassembly.hpp>
#include <ScriptListing.hpp>
#include <ScriptLuaEmitter.hpp>
#include <ScriptScnFile.hpp>
#include <ScriptStructuring.hpp>
#include <ScriptWarps.hpp>
#include <ScriptYaml.hpp>

#include <algorithm>
#include <array>
#include <format>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "ScriptWarpExtraction.hpp"
#include "asset_names.hpp"
#include "map_extractors.hpp"
#include "story_conversion.hpp"

namespace dwe::dwx {

namespace {

constexpr std::string_view MapHeadPath = "SCN/MAPHEAD.SCN";
constexpr std::string_view ScriptPackPath = "SCN/DG.SCN";
// data/new_game_stats: what the new-game script sets.
constexpr std::string_view NewGameStatsDocument = "new_game_stats";
// The language of the story's text catalogs: the script texts decode with the US release's charset
// (text::decodeScriptText).
constexpr std::string_view StoryLanguage = "en";

// What the listings of a file add up to, for the notes.
struct Totals {
  std::size_t scripts = 0;
  std::size_t instructions = 0;
  std::size_t texts = 0;
  std::size_t unreachable = 0;
  std::size_t padding = 0; // bytes after the end of the code
  std::size_t modules = 0; // Lua modules
  std::size_t luaBytes = 0;
};

// The Lua module of a script (formats::script::convertScriptToLua), its line map and its English
// texts: story/<n>, story/<n>_lines and text/en/story_<n>. A script that does not convert is an
// unknown; its listing is still written.
core::Result<void> addStory(Extraction& extraction, Totals& totals, std::optional<std::size_t> id,
                            const formats::script::Disassembly& disassembly, const Disc& disc) {
  formats::script::LuaModuleName name = storyModuleName(id);
  if (const GameTables* tables = disc.tables(); tables != nullptr) {
    name.species = tables->ids.digimon;
  }
  const auto module =
      formats::script::convertScriptToLua(formats::script::listingOf(disassembly), name);
  if (!module) {
    extraction.unknowns.push_back(
        std::format("{}: no Lua module: {}", name.source, module.error().message));
    return {};
  }
  const auto moduleId = names::storyModule(name.script);
  if (!moduleId) {
    return std::unexpected{moduleId.error()};
  }
  const auto code = std::as_bytes(std::span{module->code});
  extraction.outputs.push_back(
      OutputFile{.id = *moduleId,
                 .extension = "lua",
                 .bytes = std::vector<std::byte>(code.begin(), code.end())});
  auto lines = yamlOutput(names::storyLines(name.script), formats::script::luaLinesToYaml(*module));
  if (!lines) {
    return std::unexpected{lines.error()};
  }
  extraction.outputs.push_back(std::move(*lines));
  if (!module->texts.empty()) {
    auto texts = yamlOutput(names::textTable(StoryLanguage, name.textSource),
                            formats::script::luaTextsToYaml(*module));
    if (!texts) {
      return std::unexpected{texts.error()};
    }
    extraction.outputs.push_back(std::move(*texts));
  }
  ++totals.modules;
  totals.luaBytes += module->code.size();
  return {};
}

// Disassembles one script and adds its listing. Every byte up to the end of the code must decode;
// what follows it is the padding of the script's sectors, which nothing reads.
core::Result<void> addScript(Extraction& extraction, Totals& totals, const Disc& disc,
                             std::string_view volumePath, std::optional<std::size_t> id,
                             std::span<const std::byte> script) {
  const std::string name = id ? std::format("script {}", *id) : std::string{"the script"};
  auto disassembly = formats::script::disassembleScript(script);
  if (!disassembly) {
    extraction.unknowns.push_back(std::format("{}: {}", name, disassembly.error().message));
    return {};
  }
  for (const std::string& unknown : disassembly->unknowns) {
    extraction.unknowns.push_back(std::format("{}: {}", name, unknown));
  }
  auto output =
      yamlOutput(names::scriptListing(volumePath, id), formats::script::scriptToYaml(*disassembly));
  if (!output) {
    return std::unexpected{output.error()};
  }
  extraction.outputs.push_back(std::move(*output));
  if (auto added = addStory(extraction, totals, id, *disassembly, disc); !added) {
    return added;
  }
  ++totals.scripts;
  totals.instructions += disassembly->instructions.size();
  totals.texts += static_cast<std::size_t>(
      std::ranges::count_if(disassembly->instructions, [](const formats::script::Instruction& i) {
        return i.text.has_value();
      }));
  totals.unreachable += disassembly->unreachable;
  totals.padding += script.size() - std::min<std::size_t>(disassembly->codeEnd, script.size());
  return {};
}

// The partner's stats at the start of a new game, which the new-game script sets
// (formats::script::findNewGameStats): data/new_game_stats. A script without them is noted and
// writes nothing.
core::Result<void> addNewGameStats(Extraction& extraction, const Disc& disc,
                                   std::span<const std::byte> script) {
  const auto disassembly = formats::script::disassembleScript(script);
  if (!disassembly) {
    return {};
  }
  const auto stats = formats::script::findNewGameStats(*disassembly);
  if (!stats) {
    extraction.notes.push_back(
        std::format("script {} does not set the new game's stats ({}); data/{} is not written",
                    formats::script::NewGameScript, stats.error().message, NewGameStatsDocument));
    return {};
  }
  const std::string partner =
      names::digimonSlug(disc.tables(), static_cast<std::size_t>(stats->partnerType));
  auto output = yamlOutput(names::tableDocument(NewGameStatsDocument),
                           formats::script::newGameStatsToYaml(*stats, partner));
  if (!output) {
    return std::unexpected{output.error()};
  }
  extraction.outputs.push_back(std::move(*output));
  return {};
}

void noteTotals(Extraction& extraction, const Totals& totals) {
  extraction.notes.push_back(std::format("{} scripts, {} instructions, {} texts", totals.scripts,
                                         totals.instructions, totals.texts));
  extraction.notes.push_back(
      std::format("{} Lua modules in story/, {} bytes", totals.modules, totals.luaBytes));
  extraction.notes.push_back(
      std::format("{} instructions are not reached from any section; they are kept in the "
                  "listings (most are an unreachable jump after an END_SECTION)",
                  totals.unreachable));
  if (totals.padding != 0) {
    extraction.notes.push_back(
        std::format("{} bytes after the end of the scripts' code are the padding of their "
                    "sectors: leftovers that nothing reads",
                    totals.padding));
  }
}

core::Result<Extraction> extractScriptPack(const Disc& disc, std::span<const std::byte> file) {
  auto slots = formats::script::readScriptTable(file);
  if (!slots) {
    return std::unexpected{slots.error()};
  }
  Extraction extraction;
  Totals totals;
  const std::size_t tableEnd = (slots->size() + 1) * sizeof(std::uint32_t);
  const std::size_t tableBytes =
      std::min<std::size_t>(formats::script::ScriptTableSize, slots->front().offset);
  if (tableEnd < tableBytes) {
    const auto rest = file.subspan(tableEnd, tableBytes - tableEnd);
    const auto leftovers =
        std::ranges::count_if(rest, [](std::byte b) { return b != std::byte{0}; });
    if (leftovers != 0) {
      extraction.notes.push_back(
          std::format("the table holds {} script offsets; {} of the {} bytes after them "
                      "up to the first script are leftovers that nothing reads",
                      slots->size(), leftovers, rest.size()));
    }
  }
  // initializeScripts loads MAPHEAD.SCN as script 0, so the copy in this file is never read.
  std::optional<std::vector<std::byte>> mapHead;
  if (const formats::disc::IsoFile* mapHeadFile = disc.findFile(MapHeadPath);
      mapHeadFile != nullptr) {
    auto bytes = formats::disc::readIsoFile(disc.source(), *mapHeadFile);
    if (!bytes) {
      return std::unexpected{bytes.error()};
    }
    mapHead = std::move(*bytes);
  }
  std::map<std::uint16_t, std::span<const std::byte>> scripts;
  for (std::size_t id = 0; id < slots->size(); ++id) {
    const auto script = file.subspan((*slots)[id].offset, (*slots)[id].size);
    scripts[static_cast<std::uint16_t>(id)] =
        id == 0 && mapHead ? std::span<const std::byte>{*mapHead} : script;
    // Both would be story/000. A slot runs up to the next script, so the copy is followed by its
    // slot's padding.
    if (id == 0 && mapHead) {
      if (script.size() < mapHead->size() ||
          !std::ranges::equal(script.first(mapHead->size()), *mapHead)) {
        return core::fail(
            std::format("script 0 is not a copy of {}: both would be script 0 of the story, "
                        "and the game only loads {}",
                        MapHeadPath, MapHeadPath));
      }
      extraction.notes.push_back(
          std::format("script 0 is a copy of {}, which the game loads instead; it is "
                      "extracted from that file",
                      MapHeadPath));
      continue;
    }
    if (auto added = addScript(extraction, totals, disc, ScriptPackPath, id, script); !added) {
      return std::unexpected{added.error()};
    }
    if (id == formats::script::NewGameScript) {
      if (auto added = addNewGameStats(extraction, disc, script); !added) {
        return std::unexpected{added.error()};
      }
    }
  }
  if (auto added = addScriptWarps(extraction, disc, scripts); !added) {
    return std::unexpected{added.error()};
  }
  noteTotals(extraction, totals);
  return extraction;
}

} // namespace

bool handlesScriptFile(std::string_view path) {
  return path == MapHeadPath || path == ScriptPackPath;
}

core::Result<Extraction> extractScriptFile(const Disc& disc, const formats::disc::IsoFile& file) {
  const auto bytes = formats::disc::readIsoFile(disc.source(), file);
  if (!bytes) {
    return std::unexpected{bytes.error()};
  }
  if (file.path == ScriptPackPath) {
    return extractScriptPack(disc, *bytes);
  }
  Extraction extraction;
  Totals totals;
  if (auto added = addScript(extraction, totals, disc, file.path, std::nullopt, *bytes); !added) {
    return std::unexpected{added.error()};
  }
  noteTotals(extraction, totals);
  return extraction;
}

} // namespace dwe::dwx
