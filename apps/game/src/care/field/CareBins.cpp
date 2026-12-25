#include "care/field/CareBins.hpp"

#include <AssetId.hpp>
#include <CoreLog.hpp>
#include <FieldFeature.hpp>
#include <FieldParts.hpp>

#include <glm/gtc/matrix_transform.hpp>

#include <map>
#include <utility>

#include "care/field/BinReach.hpp"

namespace dwe::app {

void CareBins::load(const assets::VirtualFileSystem& files, session::PoopCareAdapter& care) {
  auto bins = game::carer::loadTrashBins(files);
  if (!bins) {
    core::logWarning("poop care: no trash bins: {}", bins.error().message);
    bins_.clear();
  } else {
    bins_ = std::move(*bins);
  }
  care.cleanup().setCityBins(game::carer::cityBins(bins_));
}

void CareBins::block(game::field::Field& field) const {
  for (const game::carer::TrashBin& bin : bins_) {
    if (bin.on(field.terrain().mapId())) {
      field.terrain().blockCells(assets::collisionCellAt(binCentre(bin)), 1, 1);
    }
  }
}

void CareBins::draw(FieldFeature& scene, bool active) {
  std::map<std::string, std::vector<glm::mat4>> drawn;
  for (const std::string& model : drawnModels_) {
    drawn[model];
  }
  drawnModels_.clear();
  if (active) {
    for (const game::carer::TrashBin& bin : bins_) {
      if (bin.on(scene.field().terrain().mapId())) {
        drawn[bin.model].push_back(glm::rotate(glm::translate(glm::mat4{1.0F}, binCentre(bin)),
                                               assets::yawFromOriginal(bin.facing),
                                               glm::vec3{0.0F, 1.0F, 0.0F}));
      }
    }
  }
  for (auto& [model, places] : drawn) {
    const auto id = assets::AssetId::parse(model);
    if (!id) {
      continue;
    }
    if (!places.empty()) {
      drawnModels_.push_back(model);
    }
    scene.parts().maps.props.setProps(*id, std::move(places));
  }
}

const game::carer::TrashBin* CareBins::nearest(std::string_view mapId, glm::vec3 player,
                                               float reach) const {
  const game::carer::TrashBin* found = nullptr;
  float nearest = reach;
  for (const game::carer::TrashBin& bin : bins_) {
    const float distance = distanceToBin(bin, player);
    if (bin.on(mapId) && distance <= nearest) {
      nearest = distance;
      found = &bin;
    }
  }
  return found;
}

} // namespace dwe::app
