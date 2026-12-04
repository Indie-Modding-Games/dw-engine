#include "field/map/FieldProps.hpp"

#include <dwe/assets/asset_id.hpp>
#include <dwe/assets/model_data.hpp>
#include <dwe/core/log.hpp>
#include <dwe/core/message.hpp>
#include <dwe/game/field/extra_toilets.hpp>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <map>
#include <string>
#include <utility>
#include <vector>

#include "core/ui/Messages.hpp"
#include "field/light/TimeOfDayLight.hpp"
#include "field/scene/FieldCore.hpp"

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
  if (found != props_.end()) {
    found->second.places = std::move(places);
    return;
  }
  if (places.empty()) {
    return;
  }
  PropSet& set = props_[model.str()];
  set.places = std::move(places);
  auto data = assets::loadModel(*core_.files, model);
  if (!data) {
    core::logWarning(
        "{}", core::formatMessage(messages::PropModelMissing, model.str(), data.error().message));
    return;
  }
  auto handle = core_.models->add(*data);
  if (!handle) {
    core::logWarning(
        "{}", core::formatMessage(messages::PropModelMissing, model.str(), handle.error().message));
    return;
  }
  set.model = *handle;
}

void FieldProps::showExtraToilets() {
  std::map<std::string, std::vector<glm::mat4>> shown;
  for (const std::string& model : extraToiletModels_) {
    shown[model];
  }
  extraToiletModels_.clear();
  for (const game::field::ExtraToilet* toilet : core_.field->extraToiletsHere()) {
    shown[toilet->model].push_back(
        glm::rotate(glm::translate(glm::mat4{1.0F}, toilet->worldPosition()), toilet->yaw(),
                    glm::vec3{0.0F, 1.0F, 0.0F}));
  }
  for (auto& [model, places] : shown) {
    const auto id = assets::AssetId::parse(model);
    if (!id) {
      core::logWarning("{}",
                       core::formatMessage(messages::PropModelMissing, model, id.error().message));
      continue;
    }
    if (!places.empty()) {
      extraToiletModels_.push_back(model);
    }
    setProps(*id, std::move(places));
  }
}

void FieldProps::submitProps() {
  for (const auto& [id, set] : props_) {
    if (!set.model) {
      continue;
    }
    for (const PropPlace& place : set.places) {
      core_.models->submit({.model = *set.model,
                            .world = place.world,
                            .joints = place.joints,
                            .tint = place.tint * timeOfDayLight_.sceneryTint(),
                            .texelOffset = place.texelOffset});
    }
  }
}

void FieldProps::submitStageProps() {
  for (const std::string& shown : core_.stage.shownProps) {
    const auto found = props_.find(shown);
    if (found == props_.end() || !found->second.model) {
      continue;
    }
    for (const PropPlace& place : found->second.places) {
      core_.models->submit({.model = *found->second.model,
                            .world = place.world,
                            .joints = place.joints,
                            .tint = place.tint,
                            .texelOffset = place.texelOffset});
    }
  }
}

} // namespace dwe::app
