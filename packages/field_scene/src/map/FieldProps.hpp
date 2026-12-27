#pragma once

#include <AssetId.hpp>

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>

#include <array>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "map/PropModels.hpp"

namespace dwe::app {

struct FieldCore;
class TimeOfDayLight;

// The same with a pose per copy: one matrix per joint of the model's skin, in model space (the
// original's linked objects, e.g. a box and its lid: map_object.c: renderToyTownBoxes); a pose
// whose count is not the skin's draws the rest pose.
struct PropPlace {
  glm::mat4 world{1.0F};
  std::vector<glm::mat4> joints;
  // Multiplies the model's colours (eab.c: EAB_setModelColor sets its primitives' colour).
  glm::vec4 tint{1.0F};
  // Moves its texel coordinates (render::ModelInstance::texelOffset).
  glm::vec2 texelOffset{0.0F};
};
// setProps: a model asked for, and the copies.
struct PropSet {
  assets::AssetId id;
  std::vector<PropPlace> places;
};

class FieldProps {
public:
  FieldProps(FieldCore& core, TimeOfDayLight& timeOfDayLight)
      : core_(core), timeOfDayLight_(timeOfDayLight) {}
  // Copies of a model of the packs drawn on the map at these world transforms until replaced for
  // that model (the partner's poop piles: partner_impl.c: renderPoop; the story's props:
  // field_story_props.hpp); no places draws none of it. A model loads the first time it has
  // places; one that fails is logged once and not drawn. On a
  // renewed map it is the renewed art's, if that has one (PropModels).
  void setProps(const assets::AssetId& model, std::vector<glm::mat4> places);
  void setPosedProps(const assets::AssetId& model, std::vector<PropPlace> places);
  // The corners of the top of the copy of a model that stands at a ground point; nothing when none
  // does.
  [[nodiscard]] std::optional<std::array<glm::vec3, 4>> topOf(const std::string& model,
                                                              glm::vec3 at) const;
  // Draws the booths of the current map's extra toilets while they are on, and none while off or
  // on another map (game::field::Field::extraToiletsHere); call it after each map entry and after
  // the option changes.
  void showExtraToilets();
  // Draws the map's figures where they are now (game::field::Figures), `alpha` of the way from the
  // last tick, and where a ridden one can go; call it before each frame.
  void showFigures(float alpha);
  void submitProps();
  // FieldStage::shownProps, while the scenery is hidden.
  void submitStageProps();

private:
  using PlacesByModel = std::map<std::string, std::vector<glm::mat4>>;
  // Draws these, and none of the ones in `last` that are not among them; `last` becomes these.
  void replaceProps(std::vector<std::string>& last, PlacesByModel shown);

  const PropModel& modelOf(const assets::AssetId& id);

  FieldCore& core_;
  TimeOfDayLight& timeOfDayLight_;
  PropModels models_;
  std::map<std::string, PropSet> props_;
  // The models showExtraToilets last drew, emptied the next time.
  std::vector<std::string> extraToiletModels_;
  // The same for showFigures.
  std::vector<std::string> figureModels_;
};

} // namespace dwe::app
