#include <CoreMessage.hpp>
#include <ModEnvironment.hpp>
#include <ScriptApiVersion.hpp>
#include <ScriptVm.hpp>

#include <algorithm>
#include <format>

#include "messages.hpp"
#include "mod_tables.hpp"
#include "script_assets.hpp"
#include "vm_state.hpp"

namespace dwe::script {
namespace {

// Reads the script asset id names, which must come from pack: a mod runs only its own scripts.
core::Result<detail::ScriptAsset> readOwnScriptAsset(const assets::VirtualFileSystem& files,
                                                     const assets::AssetId& id,
                                                     const std::string& pack) {
  auto script = detail::readScriptAsset(files, id);
  if (script && script->pack != pack) {
    return core::fail(
        core::formatMessage(messages::AssetOfAnotherPack, id.str(), script->pack, pack));
  }
  return script;
}

} // namespace

core::Result<ModEnvironment> ModEnvironment::forPack(ScriptVm& vm,
                                                     const assets::PackManifest& pack) {
  detail::VmState& state = *vm.vm_;
  if (auto compatible = assets::checkPackApi(pack, LuaApiVersion); !compatible) {
    return std::unexpected{compatible.error()};
  }
  if (auto valid = assets::checkPackId(pack.id); !valid) {
    return std::unexpected{valid.error()};
  }
  const auto known = std::ranges::find(state.mods, pack.id, &detail::ModState::pack);
  if (known != state.mods.end()) {
    return ModEnvironment{state, static_cast<std::size_t>(known - state.mods.begin())};
  }
  auto tables = detail::makeModTables(state, pack.id);
  if (!tables) {
    return core::fail(
        core::formatMessage(messages::CannotMakeEnvironment, pack.id, tables.error().message));
  }
  state.mods.push_back(detail::ModState{.pack = pack.id,
                                        .memoryOwner = state.memory.addOwner(pack.id),
                                        .tables = *tables,
                                        .assets = {},
                                        .hookFrame = {},
                                        .hookBudgetReported = {}});
  return ModEnvironment{state, state.mods.size() - 1};
}

core::Result<void> ModEnvironment::runPackScript(ScriptVm& vm,
                                                 const assets::VirtualFileSystem& files,
                                                 const assets::AssetId& id) {
  auto source = detail::resolveScript(files, id);
  if (!source) {
    return std::unexpected{source.error()};
  }
  const assets::MountedPack* pack = detail::mountedPackOf(files, **source);
  if (pack == nullptr) {
    return core::fail(core::formatMessage(messages::NoScriptAsset, id.str()));
  }
  auto environment = forPack(vm, pack->manifest);
  if (!environment) {
    return std::unexpected{environment.error()};
  }
  return environment->runAsset(files, id);
}

std::string_view ModEnvironment::pack() const {
  return vm_->mods[index_].pack;
}

core::Result<void> ModEnvironment::run(std::string_view source, std::string_view chunkName) {
  const detail::ModState& mod = vm_->mods[index_];
  return detail::runInEnvironment(*vm_, mod.tables, mod.memoryOwner, source, chunkName);
}

core::Result<void> ModEnvironment::runAsset(const assets::VirtualFileSystem& files,
                                            const assets::AssetId& id) {
  detail::ModState& mod = vm_->mods[index_];
  auto script = readOwnScriptAsset(files, id, mod.pack);
  if (!script) {
    return std::unexpected{script.error()};
  }
  detail::rememberAsset(mod.assets, files, id, script->text);
  return detail::runInEnvironment(*vm_, mod.tables, mod.memoryOwner, script->text,
                                  detail::assetChunkName(mod.pack, id));
}

core::Result<ScriptModule> ModEnvironment::loadModule(const assets::VirtualFileSystem& files,
                                                      const assets::AssetId& id) {
  const detail::ModState& mod = vm_->mods[index_];
  auto script = readOwnScriptAsset(files, id, mod.pack);
  if (!script) {
    return std::unexpected{script.error()};
  }
  auto reference = detail::loadInEnvironment(*vm_, mod.tables, mod.memoryOwner, script->text,
                                             detail::assetChunkName(mod.pack, id));
  if (!reference) {
    return std::unexpected{reference.error()};
  }
  return ScriptModule{*vm_, index_, *reference, std::format("{}:{}", mod.pack, id.str())};
}

core::Result<ScriptModule> ModEnvironment::loadModuleSource(std::string_view source,
                                                            std::string_view name) {
  const detail::ModState& mod = vm_->mods[index_];
  auto reference = detail::loadInEnvironment(*vm_, mod.tables, mod.memoryOwner, source, name);
  if (!reference) {
    return std::unexpected{reference.error()};
  }
  return ScriptModule{*vm_, index_, *reference, std::format("{}:{}", mod.pack, name)};
}

} // namespace dwe::script
