#include "story/props/StoryMapProps.hpp"

#include <AssetId.hpp>
#include <CoreMath.hpp>
#include <Field.hpp>
#include <MapDocument.hpp>

#include <glm/gtc/matrix_transform.hpp>

#include <array>
#include <cstddef>
#include <numbers>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "field/FieldFeature.hpp"
#include "field/scene/FieldParts.hpp"

namespace dwe::app {

namespace {

// The models map_object.c loads: loadDirtCartModel (GENERAL_OBJECTS 0 and 1), loadDirtPileModel,
// spawnBoulder.
constexpr std::array<std::string_view, 2> CartModels{"model/etcna/dosya", "model/etcna/hako"};
constexpr std::string_view PileModel = "model/etcna/t_yama";
constexpr std::string_view BoulderModel = "model/etcna/iwa";
// map_object.c: spawnAngemonPedestal (ANGEMON_PEDESTAL_TMD).
constexpr std::string_view PedestalModel = "model/etcna/abox";
// map_object.c: spawnGearbox (GEARBOX_TMD, GEARBOX_LOCATION) and spawnToyTownBoxes (BIG_BOX_TMD,
// SMALL_BOX_TMD and their locations). Each box is two linked objects, the box and its lid.
constexpr std::string_view GearboxModel = "model/etcna/gand";
constexpr glm::ivec3 GearboxLocation{-100, 0, 1700};
constexpr std::string_view BigBoxModel = "model/etcna/bigbox";
constexpr glm::ivec3 BigBoxLocation{500, -600, 600};
constexpr std::string_view SmallBoxModel = "model/etcna/smabox";
constexpr glm::ivec3 SmallBoxLocation{-400, -400, 600};
// map_object.c: DIRT_PILE_LOCATION.
constexpr glm::ivec3 PileLocation{2037, 0, 849};
// script 29: set_rect_impassable(0, 69, 41, 3, 2).
constexpr assets::CollisionCell PileCells{.column = 69, .row = 41};
constexpr std::int32_t PileCellsWidth = 3;
constexpr std::int32_t PileCellsHeight = 2;
// map_object.c: initializeTrainingPoop (session::trainingPoopOn).
constexpr std::string_view TrainingPoopModel = "model/etcna/try";
// map_object.c: loadWarpCrystals (WARP_CRYSTAL_TMD).
constexpr std::string_view WarpCrystalModel = "model/etcna/warp";
// renderDirtCartModel puts the cart the partner's radius plus 100 in front of it.
constexpr float CartReach = 100.0F;

// The original's field runs at 20 frames a second (main.c: gameLoop waits VSync(3)).
constexpr double OriginalFrameSeconds = 1.0 / 20.0;

float radiansOf(std::int32_t originalAngle) {
  return static_cast<float>(originalAngle) * 2.0F * std::numbers::pi_v<float> /
         static_cast<float>(core::OriginalAnglePerTurn);
}

// The ids are constants that parse; one that did not would only draw nothing.
std::optional<assets::AssetId> modelId(std::string_view id) {
  auto parsed = assets::AssetId::parse(id);
  return parsed ? std::optional{std::move(*parsed)} : std::nullopt;
}

void setProps(FieldFeature& scene, std::string_view model, std::vector<glm::mat4> places) {
  if (const auto id = modelId(model)) {
    scene.parts().maps.props.setProps(*id, std::move(places));
  }
}

// renderDirtCartModel: model 0 or 1, the partner's radius plus 100 ahead of it, turned as it is,
// on the ground (y 0).
void showCart(FieldFeature& scene, const game::field::Field& field,
              std::optional<std::int32_t> cartModel) {
  for (std::size_t model = 0; model < CartModels.size(); ++model) {
    std::vector<glm::mat4> places;
    if (cartModel && std::cmp_equal(*cartModel, model)) {
      const game::field::CharacterState& partner = field.actors().partner().state();
      const glm::mat4 turn = glm::rotate(glm::mat4{1.0F}, partner.yaw, glm::vec3{0.0F, 1.0F, 0.0F});
      const float reach = field.rules().partner.mover.radius + CartReach;
      // The original's +z ahead is the world's -z (ActorPoses::nodePoint).
      const glm::vec3 ahead = glm::vec3{turn * glm::vec4{0.0F, 0.0F, -reach, 0.0F}};
      const glm::vec3 place{partner.position.x + ahead.x, 0.0F, partner.position.z + ahead.z};
      places.push_back(glm::translate(glm::mat4{1.0F}, place) * turn);
    }
    setProps(scene, CartModels.at(model), std::move(places));
  }
}

// renderWarpCrystals: each crystal unturned at its place, its second object (linked to the first)
// WarpCrystalHeight further on (the original's y is down: core::fromOriginalAxes).
void showWarpCrystals(FieldFeature& scene, std::string_view mapId) {
  std::vector<PropPlace> crystals;
  for (const session::WarpCrystal& crystal : session::warpCrystalsOn(mapId)) {
    const glm::ivec3 place{crystal.x, session::WarpCrystalHeight, crystal.z};
    const glm::vec3 above =
        core::fromOriginalAxes(glm::vec3{0.0F, session::WarpCrystalHeight, 0.0F});
    crystals.push_back({.world = glm::translate(glm::mat4{1.0F}, assets::toWorldPosition(place)),
                        .joints = {glm::mat4{1.0F}, glm::translate(glm::mat4{1.0F}, above)},
                        .tint = glm::vec4{1.0F}});
  }
  if (const auto id = modelId(WarpCrystalModel)) {
    scene.parts().maps.props.setPosedProps(*id, std::move(crystals));
  }
}

} // namespace

bool StoryMapProps::take(const session::StoryPropRequest& request) {
  if (const auto* cart = std::get_if<session::DirtCartShown>(&request)) {
    cartModel_ = cart->model;
  } else if (const auto* pile = std::get_if<session::DirtPileShown>(&request)) {
    pileSize_ = pile->size;
  } else if (const auto* boulder = std::get_if<session::BoulderShown>(&request)) {
    boulder_ = boulder->shown ? std::optional{*boulder} : std::nullopt;
  } else if (const auto* pedestal = std::get_if<session::AngemonPedestalShown>(&request)) {
    pedestal_ = *pedestal;
  } else if (std::holds_alternative<session::ToyTownGearboxShown>(request)) {
    gearbox_ = true;
  } else if (std::holds_alternative<session::ToyTownBoxesShown>(request)) {
    // spawnToyTownBoxes closes both lids and selects no box.
    toyBoxes_ = true;
    selectedBox_ = 0;
    bigLid_ = 0;
    smallLid_ = 0;
    lidSeconds_ = 0.0;
  } else if (const auto* box = std::get_if<session::ToyTownBoxSelected>(&request)) {
    selectedBox_ = box->box;
  } else {
    return false;
  }
  return true;
}

void StoryMapProps::clear() {
  cartModel_.reset();
  pileSize_.reset();
  boulder_.reset();
  pedestal_.reset();
  gearbox_ = false;
  toyBoxes_ = false;
}

void StoryMapProps::openPile() {
  if (pileSize_ && *pileSize_ < session::DirtPileSmallestShown) {
    scene_->field().terrain().openCells(PileCells, PileCellsWidth, PileCellsHeight);
  }
}

void StoryMapProps::advance(double seconds) {
  // renderToyTownBoxes turns the selected box's lid once a frame it draws the boxes.
  if (!toyBoxes_ ||
      (selectedBox_ != session::ToyTownBigBox && selectedBox_ != session::ToyTownSmallBox)) {
    lidSeconds_ = 0.0;
    return;
  }
  lidSeconds_ += seconds;
  while (lidSeconds_ >= OriginalFrameSeconds) {
    lidSeconds_ -= OriginalFrameSeconds;
    std::int32_t& lid = selectedBox_ == session::ToyTownBigBox ? bigLid_ : smallLid_;
    lid = session::toyTownLidAfterFrame(lid);
  }
}

void StoryMapProps::show() {
  const game::field::Field& field = scene_->field();
  showCart(*scene_, field, cartModel_);
  // renderDirtPile and loadDirtPileModel: scaled by size / 15, drawn from size 6 up.
  std::vector<glm::mat4> pile;
  if (pileSize_ && *pileSize_ >= session::DirtPileSmallestShown) {
    const float scale =
        static_cast<float>(*pileSize_) / static_cast<float>(session::DirtPileFullSize);
    pile.push_back(glm::scale(
        glm::translate(glm::mat4{1.0F}, assets::toWorldPosition(PileLocation)), glm::vec3{scale}));
  }
  setProps(*scene_, PileModel, std::move(pile));
  // projectPosition: turned about x, then placed.
  std::vector<glm::mat4> boulder;
  if (boulder_) {
    const glm::vec3 place = assets::toWorldPosition({boulder_->x, boulder_->y, boulder_->z});
    boulder.push_back(glm::rotate(glm::translate(glm::mat4{1.0F}, place),
                                  radiansOf(boulder_->pitch), glm::vec3{1.0F, 0.0F, 0.0F}));
  }
  setProps(*scene_, BoulderModel, std::move(boulder));
  // renderAngemonPedestal: unturned at (x, 0, z), while the map layer is drawn.
  std::vector<glm::mat4> pedestal;
  if (pedestal_) {
    pedestal.push_back(
        glm::translate(glm::mat4{1.0F}, assets::toWorldPosition({pedestal_->x, 0, pedestal_->z})));
  }
  setProps(*scene_, PedestalModel, std::move(pedestal));
  // renderGearbox: unturned at its place.
  std::vector<glm::mat4> gearbox;
  if (gearbox_) {
    gearbox.push_back(glm::translate(glm::mat4{1.0F}, assets::toWorldPosition(GearboxLocation)));
  }
  setProps(*scene_, GearboxModel, std::move(gearbox));
  // renderToyTownBoxes: each box at its place, its lid (the second object, linked to the box)
  // turned about its x axis by its progress.
  const auto box = [this](const glm::ivec3 location, std::int32_t lid) {
    std::vector<PropPlace> places;
    if (toyBoxes_) {
      places.push_back({.world = glm::translate(glm::mat4{1.0F}, assets::toWorldPosition(location)),
                        .joints = {glm::mat4{1.0F}, glm::rotate(glm::mat4{1.0F}, radiansOf(lid),
                                                                glm::vec3{1.0F, 0.0F, 0.0F})},
                        .tint = glm::vec4{1.0F}});
    }
    return places;
  };
  if (const auto id = modelId(BigBoxModel)) {
    scene_->parts().maps.props.setPosedProps(*id, box(BigBoxLocation, bigLid_));
  }
  if (const auto id = modelId(SmallBoxModel)) {
    scene_->parts().maps.props.setPosedProps(*id, box(SmallBoxLocation, smallLid_));
  }
  // renderTrainingPoop: drawn on its map while the map layer is (FieldScene leaves props out when
  // the scenery is hidden).
  std::vector<glm::mat4> poop;
  if (const auto place = session::trainingPoopOn(field.terrain().mapId())) {
    poop.push_back(
        glm::translate(glm::mat4{1.0F}, assets::toWorldPosition({place->x, place->y, place->z})));
  }
  setProps(*scene_, TrainingPoopModel, std::move(poop));
  showWarpCrystals(*scene_, field.terrain().mapId());
}

} // namespace dwe::app
