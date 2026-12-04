#include "coop/battle_view/CoopBattleEffects.hpp"

#include <dwe/assets/digimon_table.hpp>
#include <dwe/assets/model_data.hpp>
#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/render/map_camera.hpp>

#include <cmath>
#include <span>
#include <utility>

#include "battle_motion.hpp"
#include "battle_scene_view.hpp"
#include "field_scene.hpp"

namespace dwe::app {

namespace {

namespace coop = game::coop;

constexpr std::int32_t AngleMask = 0xFFF;
constexpr double YawToAngle = 4096.0 / 65536.0;

// The figure's yaw (assets::yawOfDirection over 65536) as the original's rotation.vy, which turns
// the other way (BattleEffectBodies: rotationOf).
std::int32_t rotationOf(std::uint16_t yaw) {
  return static_cast<std::int32_t>(std::lround(-static_cast<double>(yaw) * YawToAngle)) & AngleMask;
}

std::int16_t figureSlotOf(std::optional<std::int32_t> npc) {
  return npc ? static_cast<std::int16_t>(*npc) : coop::PartnerFigureSlot;
}

} // namespace

void CoopBattleEffects::start(const coop::BattleBegin& begin, const Sources& sources,
                              FieldScene& scene) {
  stop(scene);
  sources_ = sources;
  std::vector<std::optional<std::int32_t>> npcs{std::nullopt};
  for (const std::int16_t enemy : begin.enemyNpcs) {
    npcs.emplace_back(enemy);
  }
  for (const coop::PlayerId ally : begin.allies) {
    npcs.emplace_back(FieldScene::allyFighterSlot(ally));
  }
  std::vector<game::battle::EffectBody> bodies;
  std::vector<std::int32_t> nodeCounts;
  for (std::size_t fighter = 0; fighter < npcs.size(); ++fighter) {
    game::battle::EffectBody body;
    const std::string species =
        fighter < begin.species.size() ? begin.species[fighter] : std::string{};
    body.species =
        sources.rules != nullptr ? std::string{sources.rules->originalTypeOf(species)} : species;
    std::int32_t nodes = 0;
    if (const assets::DigimonRow* row =
            sources.species != nullptr ? sources.species->find(species) : nullptr) {
      body.radius = row->radius;
      body.height = row->height;
      nodes = row->boneCount;
    }
    bodies.push_back(std::move(body));
    nodeCounts.push_back(nodes);
  }
  bodies_.emplace(scene, std::move(npcs), std::move(bodies));
  particles_.emplace();
  particles_->setNodeCounts(std::move(nodeCounts));
  if (sources.files != nullptr && sources.sound != nullptr && sources.moves != nullptr) {
    effects_.emplace(*sources.files, *sources.sound);
    effects_->setBodies(*bodies_);
    effects_->useRolls(nullptr, &*particles_);
  }
}

void CoopBattleEffects::follow(const coop::BattleFrame& frame, FieldScene& scene) {
  if (!bodies_) {
    return;
  }
  bodies_->place(frame);
  const std::size_t moveCount = sources_.moves != nullptr ? sources_.moves->size() : 0;
  const std::vector<game::battle::Fighter> fighters = bodies_->standing();
  for (const CoopCueFollower::Step& step : cues_.follow(frame, moveCount)) {
    for (const coop::BattleSpark& spark : step.sparks) {
      particles_->spawn(particles_->ownRolls(),
                        static_cast<game::battle::HitParticles::Spark>(spark.spark), spark.kind,
                        spark.at, spark.fighter, spark.lifetime);
    }
    particles_->tick(particles_->ownRolls(), fighters);
    if (effects_) {
      if (const render::MapCamera* camera = scene.camera()) {
        effects_->setView(effectViewOf(*camera));
      }
      effects_->frame(step.events, *sources_.moves);
      ++frames_;
    }
  }
  showBattleEffects(scene, effects_ ? &*effects_ : nullptr, true, frames_);
  scene.setHitParticles(particles_);
}

void CoopBattleEffects::stop(FieldScene& scene) {
  if (effects_) {
    effects_->end();
    effects_.reset();
    showBattleEffects(scene, nullptr, false, frames_);
  }
  if (particles_) {
    particles_.reset();
    scene.setHitParticles(std::nullopt);
  }
  bodies_.reset();
  cues_.reset();
}

void CoopBattleEffects::Bodies::place(const coop::BattleFrame& frame) {
  for (std::size_t fighter = 0; fighter < npcs_.size(); ++fighter) {
    const std::int16_t slot = figureSlotOf(npcs_[fighter]);
    const auto figure = std::ranges::find(frame.figures, slot, &coop::BattleFigure::slot);
    if (figure != frame.figures.end()) {
      bodies_[fighter].location = {.x = figure->x, .y = 0, .z = -figure->z};
      bodies_[fighter].rotationY = rotationOf(figure->yaw);
    }
    if (fighter < frame.fighters.size()) {
      bodies_[fighter].standing = !frame.fighters[fighter].down && !frame.fighters[fighter].ranOff;
    }
  }
}

std::optional<game::battle::EffectBody>
CoopBattleEffects::Bodies::body(game::battle::FighterId fighter) const {
  if (fighter >= bodies_.size()) {
    return std::nullopt;
  }
  return bodies_[fighter];
}

std::optional<game::battle::EffectMatrix>
CoopBattleEffects::Bodies::node(game::battle::FighterId fighter, std::int32_t index) const {
  if (fighter >= npcs_.size() || index < 0) {
    return std::nullopt;
  }
  const std::optional<std::int32_t> npc = npcs_[fighter];
  const assets::ModelData* model = scene_->fighterModel(npc);
  const std::optional<std::span<const assets::NodeTransform>> pose = scene_->fighterPose(npc);
  if (model == nullptr || !pose) {
    return std::nullopt;
  }
  const std::optional<std::vector<game::battle::BonePose>> chain =
      boneChain(*model, *pose, static_cast<std::uint32_t>(scene_->fighterEffectJoint(npc, index)));
  if (!chain) {
    return std::nullopt;
  }
  return game::battle::boneMatrix(bodies_[fighter], *chain);
}

std::vector<game::battle::FighterId> CoopBattleEffects::Bodies::fighters() const {
  std::vector<game::battle::FighterId> out;
  for (game::battle::FighterId id = 0; id < bodies_.size(); ++id) {
    out.push_back(id);
  }
  return out;
}

game::battle::Point CoopBattleEffects::Bodies::ground(const game::battle::EffectVector& at) const {
  return {.x = at.x, .z = -at.z};
}

std::vector<game::battle::Fighter> CoopBattleEffects::Bodies::standing() const {
  std::vector<game::battle::Fighter> out(bodies_.size());
  for (std::size_t id = 0; id < bodies_.size(); ++id) {
    out[id].position = {.x = bodies_[id].location.x, .z = -bodies_[id].location.z};
    out[id].combatant.radius = bodies_[id].radius;
    out[id].combatant.height = bodies_[id].height;
  }
  return out;
}

} // namespace dwe::app
