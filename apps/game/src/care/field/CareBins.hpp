#pragma once

#include <CarerBins.hpp>
#include <Field.hpp>
#include <MapDocument.hpp>
#include <PoopCareAdapter.hpp>
#include <VirtualFileSystem.hpp>

#include <glm/vec3.hpp>

#include <cmath>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace dwe::app {

class FieldFeature;

[[nodiscard]] inline glm::vec3 binCentre(const game::carer::TrashBin& bin) {
  return assets::toWorldPosition({bin.x, 0, bin.z});
}

[[nodiscard]] inline float flatDistance(glm::vec3 a, glm::vec3 b) {
  return std::hypot(a.x - b.x, a.z - b.z);
}

// The trash bins of field/trash_bins: solid on their maps and drawn while the care is on.
class CareBins {
public:
  CareBins() = default;
  explicit CareBins(std::vector<game::carer::TrashBin> bins) : bins_(std::move(bins)) {}

  // Reads the bins and hands the care File City's.
  void load(const assets::VirtualFileSystem& files, session::PoopCareAdapter& care);
  // Makes the current map's bins solid.
  void block(game::field::Field& field) const;
  // Draws the current map's bins, or takes them away when the care is off.
  void draw(FieldFeature& scene, bool active);
  // The bin of the map whose cell is nearest the player, within reach of it.
  [[nodiscard]] const game::carer::TrashBin* nearest(std::string_view mapId, glm::vec3 player,
                                                     float reach) const;

private:
  std::vector<game::carer::TrashBin> bins_;
  std::vector<std::string> drawnModels_;
};

} // namespace dwe::app
