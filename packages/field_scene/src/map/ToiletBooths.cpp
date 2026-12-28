#include "map/ToiletBooths.hpp"

#include <AnimationClipSampling.hpp>
#include <Field.hpp>
#include <FieldActor.hpp>
#include <ModelData.hpp>
#include <SceneComponents.hpp>

#include <glm/common.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/vec3.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>

#include "actors/FieldCast.hpp"
#include "actors/SpeciesModels.hpp"
#include "map/FieldProps.hpp"
#include "scene/FieldCore.hpp"

namespace dwe::app {

namespace {

using game::field::ExtraToilet;
using game::field::PartnerRoom;

// How long a booth takes to change its size.
constexpr double GrowthSeconds = 0.6;
// The clip a partner stands still with.
constexpr std::uint32_t IdleClip = 0;

float eased(double seconds) {
  return glm::smoothstep(0.0F, 1.0F, static_cast<float>(seconds / GrowthSeconds));
}

} // namespace

PartnerRoom ToiletBooths::roomOf(const FieldActor& actor, float scale) {
  const auto [found, added] = rooms_.try_emplace(actor.character.model.str());
  PartnerRoom& room = found->second;
  if (added && actor.model != nullptr) {
    const animation::PoseBox box =
        animation::poseBox(*actor.model, actor.model->findClip(IdleClip));
    room = {.width = box.high.x - box.low.x,
            .height = box.high.y,
            .ahead = box.high.z,
            .behind = -box.low.z};
  }
  return {.width = room.width * scale,
          .height = room.height * scale,
          .ahead = room.ahead * scale,
          .behind = room.behind * scale};
}

PartnerRoom ToiletBooths::room() {
  PartnerRoom room;
  if (cast_.partnerActor != nullptr) {
    room = roomOf(*cast_.partnerActor, species_.partnerSpeciesScale);
  }
  for (const auto& [id, body] : cast_.coopBodies) {
    if (body.partner.shown && body.partner.actor != nullptr) {
      room = room.with(roomOf(*body.partner.actor, body.partner.scale));
    }
  }
  return room;
}

std::vector<glm::vec3> ToiletBooths::standing() const {
  std::vector<glm::vec3> standing;
  for (const auto& [entity, transform] :
       core_.world.registry().view<const scene::Transform>().each()) {
    standing.push_back(transform.position);
  }
  return standing;
}

void ToiletBooths::follow() {
  auto& toilets = core_.field->terrain().toilets();
  const std::vector<const ExtraToilet*> here = toilets.here();
  if (here.empty()) {
    return;
  }
  std::vector<Growth> before;
  before.reserve(here.size());
  for (const ExtraToilet* toilet : here) {
    before.push_back({.side = static_cast<float>(toilet->booth.side),
                      .place = toilet->worldPosition(),
                      .seconds = 0.0});
  }
  if (!toilets.fit(room(), standing())) {
    return;
  }
  const std::vector<const ExtraToilet*> after = toilets.here();
  growths_.resize(after.size(), Growth{.seconds = GrowthSeconds});
  for (std::size_t i = 0; i < after.size(); ++i) {
    if (static_cast<float>(after[i]->booth.side) != before[i].side) {
      growths_[i] = before[i];
    }
  }
  draw();
}

void ToiletBooths::show() {
  core_.field->terrain().toilets().fit(room(), standing());
  growths_.clear();
  draw();
}

void ToiletBooths::advance(double seconds) {
  if (growths_.empty()) {
    return;
  }
  for (Growth& growth : growths_) {
    growth.seconds += seconds;
  }
  draw();
  if (std::ranges::all_of(growths_,
                          [](const Growth& each) { return each.seconds >= GrowthSeconds; })) {
    growths_.clear();
  }
}

void ToiletBooths::draw() {
  std::map<std::string, std::vector<glm::mat4>> shown;
  const std::vector<const ExtraToilet*> here = core_.field->terrain().toilets().here();
  for (std::size_t i = 0; i < here.size(); ++i) {
    const ExtraToilet& toilet = *here[i];
    glm::vec3 place = toilet.worldPosition();
    float size = 1.0F;
    if (i < growths_.size() && growths_[i].seconds < GrowthSeconds) {
      const float grown = eased(growths_[i].seconds);
      place = glm::mix(growths_[i].place, place, grown);
      size = glm::mix(growths_[i].side / static_cast<float>(toilet.booth.side), 1.0F, grown);
    }
    shown[toilet.booth.model].push_back(
        glm::scale(glm::rotate(glm::translate(glm::mat4{1.0F}, place), toilet.yaw(),
                               glm::vec3{0.0F, 1.0F, 0.0F}),
                   glm::vec3{size}));
  }
  props_.replaceProps(shown_, std::move(shown));
}

} // namespace dwe::app
