#include "script_assets.hpp"

#include <CoreMessage.hpp>
#include <FileSystem.hpp>
#include <ScriptEngineCode.hpp>

#include <algorithm>
#include <format>
#include <ranges>

#include "messages.hpp"

namespace dwe::script::detail {
namespace {

constexpr std::string_view LuaExtension = ".lua";

// The largest script the VM compiles. The game's longest scripts are a few tens of KiB; compiling
// one runs outside any call's budget, so a pack cannot make the engine copy and parse a huge text.
constexpr std::size_t MaxScriptBytes = std::size_t{1} << 20;

} // namespace

core::Result<const assets::AssetSource*> resolveScript(const assets::VirtualFileSystem& files,
                                                       const assets::AssetId& id) {
  const assets::AssetSource* source = files.resolve(id);
  if (source == nullptr) {
    return core::fail(core::formatMessage(messages::NoScriptAsset, id.str()));
  }
  return source;
}

const assets::MountedPack* mountedPackOf(const assets::VirtualFileSystem& files,
                                         const assets::AssetSource& source) {
  const auto pack =
      std::ranges::find(files.packs(), source.packId,
                        [](const assets::MountedPack& mounted) { return mounted.manifest.id; });
  return pack != files.packs().end() ? &*pack : nullptr;
}

PackPlace packPlaceOf(const assets::VirtualFileSystem& files, const assets::AssetSource& source) {
  const assets::MountedPack* pack = mountedPackOf(files, source);
  return pack != nullptr ? PackPlace{.layer = pack->manifest.layer, .origin = pack->origin}
                         : PackPlace{};
}

core::Result<ScriptAsset> readScriptAsset(const assets::VirtualFileSystem& files,
                                          const assets::AssetId& id) {
  auto resolved = resolveScript(files, id);
  if (!resolved) {
    return std::unexpected{resolved.error()};
  }
  const assets::AssetSource* source = *resolved;
  if (auto lua = checkLuaFile(id, assets::pathText(source->file.extension()),
                              assets::pathText(source->file));
      !lua) {
    return std::unexpected{lua.error()};
  }
  // The file systems have no size query: the cap applies once the bytes are read, before any copy
  // or compile.
  auto bytes = files.read(id);
  if (!bytes) {
    return std::unexpected{bytes.error()};
  }
  auto text = scriptTextOf(id, *bytes);
  if (!text) {
    return std::unexpected{text.error()};
  }
  const PackPlace place = packPlaceOf(files, *source);
  return ScriptAsset{.text = std::move(*text),
                     .pack = source->packId,
                     .layer = place.layer,
                     .origin = place.origin};
}

core::Result<ScriptAsset> readEngineScriptAsset(const assets::VirtualFileSystem& files,
                                                const assets::AssetId& id) {
  auto script = readScriptAsset(files, id);
  if (script && !isEngineCode(script->origin, script->layer)) {
    return core::fail(core::formatMessage(messages::EngineScriptFromMod, id.str(), script->pack,
                                          assets::originName(script->origin),
                                          assets::layerName(script->layer)));
  }
  return script;
}

core::Result<void> checkLuaFile(const assets::AssetId& id, std::string_view extension,
                                std::string_view file) {
  if (extension != LuaExtension) {
    return core::fail(core::formatMessage(messages::NotLuaScript, id.str(), file));
  }
  return {};
}

core::Result<std::string> scriptTextOf(const assets::AssetId& id,
                                       std::span<const std::byte> bytes) {
  if (bytes.size() > MaxScriptBytes) {
    return core::fail(
        core::formatMessage(messages::ScriptTooLarge, id.str(), bytes.size(), MaxScriptBytes));
  }
  return bytes | std::views::transform([](std::byte b) { return static_cast<char>(b); }) |
         std::ranges::to<std::string>();
}

std::string assetChunkName(std::string_view pack, const assets::AssetId& id) {
  return std::format("@{}:{}", pack, id.str());
}

} // namespace dwe::script::detail
