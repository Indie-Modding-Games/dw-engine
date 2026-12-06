#include <CoreMessage.hpp>
#include <ScriptEngineCode.hpp>

#include <string_view>

#include "messages.hpp"
#include "script_assets.hpp"

namespace dwe::script {
namespace {

// Whether the pack whose file wins an id provides engine code; the error names the pack, its origin
// and its layer.
core::Result<void> checkEngineCode(const assets::VirtualFileSystem& files,
                                   const assets::AssetId& id, std::string_view message) {
  const assets::AssetSource* source = files.resolve(id);
  if (source == nullptr) {
    return core::fail(core::formatMessage(messages::NoCodeAsset, id.str()));
  }
  const auto [layer, origin] = detail::packPlaceOf(files, *source);
  if (!isEngineCode(origin, layer)) {
    return core::fail(core::formatMessage(message, id.str(), source->packId,
                                          assets::originName(origin), assets::layerName(layer)));
  }
  return {};
}

} // namespace

bool isEngineCode(assets::PackOrigin origin, assets::Layer layer) {
  return origin == assets::PackOrigin::Engine && assets::isEngineLayer(layer);
}

core::Result<void> checkEngineScript(const assets::VirtualFileSystem& files,
                                     const assets::AssetId& id) {
  return checkEngineCode(files, id, messages::EngineScriptFromMod);
}

core::Result<void> checkEngineDocument(const assets::VirtualFileSystem& files,
                                       const assets::AssetId& id) {
  return checkEngineCode(files, id, messages::EngineDocumentFromMod);
}

} // namespace dwe::script
