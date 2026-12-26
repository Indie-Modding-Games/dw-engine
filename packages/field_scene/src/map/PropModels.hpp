#pragma once

#include <AssetId.hpp>
#include <CoreError.hpp>
#include <ModelRenderer.hpp>

#include <functional>
#include <map>
#include <optional>
#include <utility>

#include "map/PropCrown.hpp"

namespace dwe::assets {
struct ModelData;
class VirtualFileSystem;
} // namespace dwe::assets

namespace dwe::app {

// A loaded model of the props; nothing in it when it failed.
struct PropModel {
  std::optional<render::ModelHandle> handle;
  std::optional<PropCrown> crown;
};

// The models of the props, each file loaded once: a map drawn with the renewed art shows that
// art's own model where it has one, and the game's anywhere else (assets::loadMapModel).
class PropModels {
public:
  using Upload = std::function<core::Result<render::ModelHandle>(const assets::ModelData&)>;

  // Loads it the first time; a model that fails is logged then.
  const PropModel& of(const assets::VirtualFileSystem& files, const assets::AssetId& id,
                      bool renewedMap, const Upload& upload);
  // Nothing before of() loads it.
  [[nodiscard]] const PropModel* find(const assets::VirtualFileSystem& files,
                                      const assets::AssetId& id, bool renewedMap) const;

private:
  // The id, and whether it is the renewed art's file.
  std::map<std::pair<assets::AssetId, bool>, PropModel> models_;
};

} // namespace dwe::app
