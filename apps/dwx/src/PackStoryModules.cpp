#include "PackStoryModules.hpp"

#include <AssetId.hpp>
#include <CoreMessage.hpp>
#include <CoreYaml.hpp>
#include <FileSystem.hpp>
#include <ScriptLuaReader.hpp>

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <format>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "messages.hpp"

namespace dwe::dwx {

namespace {

namespace script = formats::script;

constexpr std::string_view StoryPrefix = "story/";
// The story patches (session::StoryPatchFolder, apps/docs/modding/story.md).
constexpr std::string_view PatchFolder = "story/patches/";
constexpr std::string_view LinesSuffix = "_lines";

std::string storyTextOf(const std::vector<std::byte>& bytes) {
  std::string text(bytes.size(), '\0');
  std::ranges::transform(bytes, text.begin(), [](std::byte b) { return static_cast<char>(b); });
  return text;
}

// The script number of a story module's id, story/<digits>; nothing for other story assets.
std::optional<std::uint32_t> moduleNumber(const assets::AssetId& id) {
  const std::string_view text{id.str()};
  if (!text.starts_with(StoryPrefix)) {
    return std::nullopt;
  }
  const std::string_view digits = text.substr(StoryPrefix.size());
  std::uint32_t number = 0;
  const auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), number);
  if (digits.empty() || error != std::errc{} || end != digits.data() + digits.size()) {
    return std::nullopt;
  }
  return number;
}

// Lists failures under a heading message, one a line.
core::Error failuresError(std::string_view heading, const std::vector<std::string>& failures) {
  std::string text;
  for (const std::string& failure : failures) {
    text += "\n  " + failure;
  }
  return core::Error{core::formatMessage(heading, text)};
}

// The story patches of the packs, read, bottom of the pack stack first and by id within a pack: the
// order the game loads them in (session::StoryLuaHost), so a later one wins a section. Fails,
// naming each, on a patch the walk cannot follow: leaving it out would keep map changes the game
// no longer makes.
core::Result<std::vector<script::LuaPatch>> readPatches(const assets::VirtualFileSystem& files) {
  std::vector<std::pair<std::size_t, assets::AssetId>> found;
  for (const assets::AssetId& id : files.ids()) {
    if (!id.str().starts_with(PatchFolder)) {
      continue;
    }
    const assets::AssetSource* source = files.resolve(id);
    const auto pack =
        std::ranges::find(files.packs(), source->packId,
                          [](const assets::MountedPack& mounted) { return mounted.manifest.id; });
    found.emplace_back(static_cast<std::size_t>(pack - files.packs().begin()), id);
  }
  std::ranges::stable_sort(found, {}, &std::pair<std::size_t, assets::AssetId>::first);
  std::vector<script::LuaPatch> patches;
  std::vector<std::string> failures;
  for (const auto& [pack, id] : found) {
    const std::string name = std::format("{}:{}.lua", files.packs()[pack].manifest.id, id.str());
    auto code = readPackText(files, id.str());
    if (!code) {
      failures.push_back(std::format("{}: {}", name, code.error().message));
      continue;
    }
    auto patch = script::readLuaPatch(*code, name);
    if (!patch) {
      failures.push_back(patch.error().message);
      continue;
    }
    patches.push_back(std::move(*patch));
  }
  if (!failures.empty()) {
    return std::unexpected{failuresError(messages::ScriptWarpsBadPatches, failures)};
  }
  return patches;
}

// The names of the patches of a script, for a note.
std::string patchNames(std::span<const script::LuaPatch> patches, std::uint16_t script) {
  std::string names;
  for (const script::LuaPatch& patch : patches) {
    if (patch.script == script) {
      names += std::format("{}{}", names.empty() ? "" : ", ", patch.name);
    }
  }
  return names;
}

// A story module with the patches of its script applied (none: a script only patches give), read
// back. The patches' lines have no offsets, so a patched module is read without its line map.
core::Result<script::LuaListing>
readPatchedModule(std::string_view id, std::optional<std::string_view> code, std::uint16_t script,
                  std::span<const script::LuaPatch> patches, std::span<const std::string> maps,
                  std::vector<std::string>& notes) {
  auto composed = script::composeLuaPatches(code, script, patches);
  if (!composed) {
    return core::fail(std::format("{}: {}", id, composed.error().message));
  }
  auto module = script::readLuaModule(composed->code, nullptr, {}, maps);
  if (!module) {
    return core::fail(std::format("{}: {}", id, composed->located(module.error().message)));
  }
  notes.push_back(
      core::formatMessage(messages::ScriptWarpsPatched, id, patchNames(patches, script)));
  return module;
}

// The line map of a story module, or why it has none.
std::optional<script::LuaLineMap> readLineMap(const assets::VirtualFileSystem& files,
                                              const std::string& linesId, std::string& problem) {
  auto linesAsset = assets::AssetId::parse(linesId);
  if (!linesAsset || files.resolve(*linesAsset) == nullptr) {
    problem = core::formatMessage(messages::ScriptWarpsNoLineMap, linesId);
    return std::nullopt;
  }
  auto text = readPackText(files, linesId);
  auto yaml =
      text ? core::parseYaml(*text) : core::Result<core::YamlNode>{std::unexpected{text.error()}};
  auto map = yaml ? script::readLuaLineMap(*yaml)
                  : core::Result<script::LuaLineMap>{std::unexpected{yaml.error()}};
  if (!map) {
    problem = map.error().message;
    return std::nullopt;
  }
  return std::move(*map);
}

// A story module no patch changes, read with its line map when the pack has one.
core::Result<script::LuaListing> readPlainModule(const assets::VirtualFileSystem& files,
                                                 const std::string& id, std::string_view code,
                                                 std::span<const std::string> maps,
                                                 std::vector<std::string>& notes) {
  std::string linesProblem;
  const std::optional<script::LuaLineMap> lines =
      readLineMap(files, id + std::string{LinesSuffix}, linesProblem);
  auto module = script::readLuaModule(code, lines ? &*lines : nullptr, {}, maps);
  if (!module) {
    return core::fail(std::format("{}: {}", id, module.error().message));
  }
  if (module->lineMapProblem) {
    linesProblem = *module->lineMapProblem;
  }
  if (!module->offsets) {
    notes.push_back(core::formatMessage(messages::ScriptWarpsNoOffsets, id, linesProblem));
  }
  return module;
}

} // namespace

core::Result<std::string> readPackText(const assets::VirtualFileSystem& files,
                                       std::string_view id) {
  auto asset = assets::AssetId::parse(id);
  if (!asset) {
    return std::unexpected{asset.error()};
  }
  auto bytes = files.read(*asset);
  if (!bytes) {
    return std::unexpected{bytes.error()};
  }
  return storyTextOf(*bytes);
}

// Every story module of the packs with the packs' story patches applied, read back, by the script
// id it returns.
core::Result<std::map<std::uint16_t, script::LuaListing>>
readStoryModules(const assets::VirtualFileSystem& files, std::vector<std::string>& notes,
                 std::span<const std::string> maps) {
  auto patches = readPatches(files);
  if (!patches) {
    return std::unexpected{patches.error()};
  }
  std::set<std::uint16_t> patched;
  for (const script::LuaPatch& patch : *patches) {
    patched.insert(patch.script);
  }
  std::map<std::uint16_t, script::LuaListing> modules;
  std::vector<std::string> failures;
  const auto add = [&](std::string_view id, script::LuaListing module) {
    const std::uint16_t number = module.script;
    if (!modules.emplace(number, std::move(module)).second) {
      failures.push_back(core::formatMessage(messages::ScriptWarpsScriptTwice, id, number));
    }
  };
  for (const assets::AssetId& id : files.ids()) {
    const auto number = moduleNumber(id);
    if (!number) {
      continue;
    }
    auto code = readPackText(files, id.str());
    if (!code) {
      failures.push_back(std::format("{}: {}", id.str(), code.error().message));
      continue;
    }
    if (std::in_range<std::uint16_t>(*number) &&
        patched.erase(static_cast<std::uint16_t>(*number)) != 0) {
      auto module = readPatchedModule(id.str(), *code, static_cast<std::uint16_t>(*number),
                                      *patches, maps, notes);
      if (!module) {
        failures.push_back(module.error().message);
      } else {
        add(id.str(), std::move(*module));
      }
      continue;
    }
    auto module = readPlainModule(files, id.str(), *code, maps, notes);
    if (!module) {
      failures.push_back(module.error().message);
      continue;
    }
    add(id.str(), std::move(*module));
  }
  // The scripts that only patches give (the game runs them without a module).
  for (const std::uint16_t script : patched) {
    const std::string id = std::format("{}{:03}", StoryPrefix, script);
    auto module = readPatchedModule(id, std::nullopt, script, *patches, maps, notes);
    if (!module) {
      failures.push_back(module.error().message);
    } else {
      add(id, std::move(*module));
    }
  }
  if (!failures.empty()) {
    return std::unexpected{failuresError(messages::ScriptWarpsUnreadable, failures)};
  }
  return modules;
}

} // namespace dwe::dwx
