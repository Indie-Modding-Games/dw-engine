#pragma once

#include <AssetId.hpp>
#include <CoreError.hpp>
#include <PackManifest.hpp>
#include <VirtualFileSystem.hpp>

#include <cstddef>
#include <span>
#include <string>
#include <string_view>

namespace dwe::script::detail {

// A Lua script read from the packs: its text and the pack whose file won.
struct ScriptAsset {
  std::string text;
  std::string pack;
  assets::Layer layer = assets::Layer::Mods;
  assets::PackOrigin origin = assets::PackOrigin::Mod;
};

// The file that wins an id, or the error that no script provides it.
core::Result<const assets::AssetSource*> resolveScript(const assets::VirtualFileSystem& files,
                                                       const assets::AssetId& id);

// The mounted pack a file came from; nullptr for a pack the stack does not list.
const assets::MountedPack* mountedPackOf(const assets::VirtualFileSystem& files,
                                         const assets::AssetSource& source);

// Where the pack a file came from stands. A pack the stack does not list is no engine pack: the
// user's layer, a mod.
struct PackPlace {
  assets::Layer layer = assets::Layer::User;
  assets::PackOrigin origin = assets::PackOrigin::Mod;
};
PackPlace packPlaceOf(const assets::VirtualFileSystem& files, const assets::AssetSource& source);

// Reads the Lua script that provides an asset id. A file of another type is an error, so data never
// runs as code.
core::Result<ScriptAsset> readScriptAsset(const assets::VirtualFileSystem& files,
                                          const assets::AssetId& id);

// Reads a script asset that runs with the engine's globals, which only the engine's own layers
// (base, remaster) may provide: a mod that replaced it would get the engine's privileges, such as
// the developer console's commands.
core::Result<ScriptAsset> readEngineScriptAsset(const assets::VirtualFileSystem& files,
                                                const assets::AssetId& id);

// Fails for a file that is not Lua (extension, with the file's path in its pack for the error), so
// data never runs as code.
core::Result<void> checkLuaFile(const assets::AssetId& id, std::string_view extension,
                                std::string_view file);

// The text of a script file read whole; fails for one larger than the VM compiles.
core::Result<std::string> scriptTextOf(const assets::AssetId& id, std::span<const std::byte> bytes);

// The chunk name of a script asset, so its errors read `pack:id:line: ...`.
std::string assetChunkName(std::string_view pack, const assets::AssetId& id);

} // namespace dwe::script::detail
