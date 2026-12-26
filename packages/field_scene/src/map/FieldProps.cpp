#include "map/FieldProps.hpp"

#include <AssetId.hpp>
#include <CoreLog.hpp>
#include <CoreMessage.hpp>
#include <FieldExtraToilets.hpp>
#include <FieldSceneMessages.hpp>
#include <Figures.hpp>
#include <MapDocument.hpp>
#include <ModelData.hpp>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <array>
#include <cmath>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "light/GroundTint.hpp"
#include "light/TimeOfDayLight.hpp"
#include "scene/FieldCore.hpp"

namespace dwe::app {

void FieldProps::setProps(const assets::AssetId& model, std::vector<glm::mat4> places) {
  std::vector<PropPlace> posed;
  posed.reserve(places.size());
  for (const glm::mat4& place : places) {
    posed.push_back({.world = place, .joints = {}, .tint = glm::vec4{1.0F}});
  }
  setPosedProps(model, std::move(posed));
}

void FieldProps::setPosedProps(const assets::AssetId& model, std::vector<PropPlace> places) {
  const auto found = props_.find(model.str());
  if (found == props_.end() && places.empty()) {
    return;
  }
  const bool drawn = !places.empty();
  props_.insert_or_assign(model.str(), PropSet{.id = model, .places = std::move(places)});
  if (drawn) {
    modelOf(model);
  }
}

const PropModel& FieldProps::modelOf(const assets::AssetId& id) {
  return models_.of(*core_.files, id, core_.map.renewed,
                    [this](const assets::ModelData& data) { return core_.models->add(data); });
}

std::optional<std::array<glm::vec3, 4>> FieldProps::topOf(const std::string& model,
                                                          glm::vec3 at) const {
  constexpr float SamePlace = 1.0F;
  const auto found = props_.find(model);
  if (found == props_.end()) {
    return std::nullopt;
  }
  const PropModel* shown = models_.find(*core_.files, found->second.id, core_.map.renewed);
  if (shown == nullptr || !shown->crown) {
    return std::nullopt;
  }
  for (const PropPlace& place : found->second.places) {
    const glm::vec4 stands = place.world[3];
    if (std::abs(stands.x - at.x) < SamePlace && std::abs(stands.z - at.z) < SamePlace) {
      return shown->crown->topAt(place.world);
    }
  }
  return std::nullopt;
}

void FieldProps::showExtraToilets() {
  PlacesByModel shown;
  for (const game::field::ExtraToilet* toilet : core_.field->terrain().toilets().here()) {
    shown[toilet->model].push_back(
        glm::rotate(glm::translate(glm::mat4{1.0F}, toilet->worldPosition()), toilet->yaw(),
                    glm::vec3{0.0F, 1.0F, 0.0F}));
  }
  replaceProps(extraToiletModels_, std::move(shown));
}

void FieldProps::showFigures(float alpha) {
  PlacesByModel shown;
  const game::field::PlayStage& stage = core_.field->stage();
  // Between ticks as the characters are, so a rider and what he rides move as one.
  const float ahead = core_.field->actors().timing().smoothMotion() ? alpha : 1.0F;
  for (const game::field::FigureOnMap& each : stage.figures().all()) {
    const glm::vec3 place = glm::mix(each.drawnLast, each.raised(), ahead);
    shown[each.figure.model].push_back(glm::rotate(glm::translate(glm::mat4{1.0F}, place),
                                                   assets::yawFromOriginal(each.figure.rotation),
                                                   glm::vec3{0.0F, 1.0F, 0.0F}));
  }
  if (const game::field::FigureOnMap* ridden = stage.ride().figure()) {
    const assets::MapFigureRide& ride = *ridden->figure.ride;
    for (const game::field::RideMark& mark : stage.ride().marks().all()) {
      shown[mark.chosen ? ride.chosen : ride.mark].push_back(
          glm::translate(glm::mat4{1.0F}, mark.place));
    }
  }
  replaceProps(figureModels_, std::move(shown));
}

void FieldProps::replaceProps(std::vector<std::string>& last, PlacesByModel shown) {
  for (const std::string& model : last) {
    shown[model];
  }
  last.clear();
  for (auto& [model, places] : shown) {
    const auto id = assets::AssetId::parse(model);
    if (!id) {
      core::logWarning("{}",
                       core::formatMessage(messages::PropModelMissing, model, id.error().message));
      continue;
    }
    if (!places.empty()) {
      last.push_back(model);
    }
    setProps(*id, std::move(places));
  }
}

void FieldProps::submitProps() {
  for (const auto& [name, set] : props_) {
    if (set.places.empty()) {
      continue;
    }
    const PropModel& model = modelOf(set.id);
    if (!model.handle) {
      continue;
    }
    for (const PropPlace& place : set.places) {
      const GroundTint ground = groundTint(core_, glm::vec3{place.world[3]});
      core_.models->submit({.model = *model.handle,
                            .world = place.world,
                            .joints = place.joints,
                            .tint = place.tint * timeOfDayLight_.sceneryTint() * ground.tint,
                            .pale = ground.pale,
                            .texelOffset = place.texelOffset});
    }
  }
}

void FieldProps::submitStageProps() {
  for (const std::string& shown : core_.stage.shownProps) {
    const auto found = props_.find(shown);
    if (found == props_.end() || found->second.places.empty()) {
      continue;
    }
    const PropModel& model = modelOf(found->second.id);
    if (!model.handle) {
      continue;
    }
    for (const PropPlace& place : found->second.places) {
      core_.models->submit({.model = *model.handle,
                            .world = place.world,
                            .joints = place.joints,
                            .tint = place.tint,
                            .texelOffset = place.texelOffset});
    }
  }
}

} // namespace dwe::app
