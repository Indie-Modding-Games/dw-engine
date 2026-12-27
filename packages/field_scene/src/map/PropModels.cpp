#include "map/PropModels.hpp"

#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <FieldSceneMessages.hpp>
#include <ModelData.hpp>
#include <VirtualFileSystem.hpp>

namespace dwe::app {

const PropModel& PropModels::of(const assets::VirtualFileSystem& files, const assets::AssetId& id,
                                bool renewedMap, const Upload& upload) {
  const bool renewed = renewedMap && assets::hasRenewedModel(files, id);
  const auto [entry, added] = models_.try_emplace({id, renewed});
  PropModel& model = entry->second;
  if (!added) {
    return model;
  }
  const auto data = assets::loadMapModel(files, id, renewed);
  const auto handle = data ? upload(*data) : std::unexpected{data.error()};
  if (!handle) {
    core::logWarning(
        "{}", core::formatMessage(messages::PropModelMissing, id.str(), handle.error().message));
    return model;
  }
  model = {.handle = *handle, .crown = crownOf(*data)};
  return model;
}

const PropModel* PropModels::find(const assets::VirtualFileSystem& files, const assets::AssetId& id,
                                  bool renewedMap) const {
  const auto found = models_.find({id, renewedMap && assets::hasRenewedModel(files, id)});
  return found == models_.end() ? nullptr : &found->second;
}

} // namespace dwe::app
