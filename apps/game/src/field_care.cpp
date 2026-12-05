#include "field_care.hpp"

#include <Carer.hpp>
#include <CoreLog.hpp>
#include <MapDocument.hpp>
#include <NameKeys.hpp>

#include <algorithm>
#include <cmath>
#include <format>
#include <map>
#include <utility>

#include "field/FieldFeature.hpp"
#include "field/scene/FieldParts.hpp"

namespace dwe::app {

namespace {

constexpr float PileReach = 120.0F;
constexpr float BinReach = 170.0F;
constexpr double PoseSeconds = 0.7;
constexpr double ToastSeconds = 3.5;

constexpr std::string_view ScoopPrompt = "scoop";
constexpr std::string_view ThrowPrompt = "throw";

glm::vec3 binCentre(const game::carer::TrashBin& bin) {
  return assets::toWorldPosition({bin.x, 0, bin.z});
}

float flatDistance(glm::vec3 a, glm::vec3 b) {
  return std::hypot(a.x - b.x, a.z - b.z);
}

std::string levelKey(std::string_view id) {
  return std::format("poop_care.level.{}", id);
}

std::string achievementKey(std::string_view id) {
  return std::format("poop_care.achievement.{}.name", id);
}

} // namespace

FieldCare::FieldCare(session::GameSession& session, session::PoopCareAdapter& care,
                     session::PoopAdapter& poop, ui::Ui& ui, game::story::SoundPort* sound)
    : session_(&session), care_(&care), poop_(&poop), ui_(&ui), sound_(sound) {}

void FieldCare::loadBins(const assets::VirtualFileSystem& files) {
  auto bins = game::carer::loadTrashBins(files);
  if (!bins) {
    core::logWarning("poop care: no trash bins: {}", bins.error().message);
    bins_.clear();
  } else {
    bins_ = std::move(*bins);
  }
  care_->cleanup().setCityBins(game::carer::cityBins(bins_));
}

void FieldCare::enterMap(FieldFeature& scene) {
  if (!care_->active()) {
    return;
  }
  game::field::Field& field = scene.field();
  for (const game::carer::TrashBin& bin : bins_) {
    if (bin.on(field.mapId())) {
      field.blockCells(assets::collisionCellAt(binCentre(bin)), 1, 1);
    }
  }
}

bool FieldCare::tick(FieldFeature& scene, bool confirm, double seconds, bool walking) {
  if (toastSeconds_ > 0.0) {
    toastSeconds_ -= seconds;
    if (toastSeconds_ <= 0.0) {
      toasts_.pop_front();
      publishToast();
    }
  }
  if (poseSeconds_ > 0.0) {
    poseSeconds_ -= seconds;
    if (poseSeconds_ <= 0.0) {
      endPose(scene);
    }
    return confirm;
  }
  settleScoop(scene);
  pile_.reset();
  bin_ = nullptr;
  prompt_.clear();
  if (!care_->active() || !walking) {
    return false;
  }
  meetResidents(scene);
  takeNotices();
  const game::field::Field& field = scene.field();
  const glm::vec3 player = field.player().position;
  if (care_->gifts().hasKit() &&
      (share_ == nullptr || share_->scoop.state != FieldPileShare::Eat::State::Sent)) {
    float nearest = PileReach;
    for (const game::partner::PoopPile& pile : poop_->store().onMap(field.mapId())) {
      const float distance = flatDistance(
          player, assets::collisionCellCenter({.column = pile.tile.x, .row = pile.tile.y}));
      if (distance <= nearest) {
        nearest = distance;
        pile_ = pile.tile;
      }
    }
  }
  if (!pile_ && care_->record().bag > 0) {
    float nearest = BinReach;
    for (const game::carer::TrashBin& bin : bins_) {
      const float distance = flatDistance(player, binCentre(bin));
      if (bin.on(field.mapId()) && distance <= nearest) {
        nearest = distance;
        bin_ = &bin;
      }
    }
  }
  prompt_ = pile_ ? std::string{ScoopPrompt} : bin_ != nullptr ? std::string{ThrowPrompt} : "";
  if (!confirm || prompt_.empty()) {
    return false;
  }
  if (pile_) {
    scoop(scene, *pile_);
  } else {
    throwAway(scene, *bin_);
  }
  return true;
}

void FieldCare::scoop(FieldFeature& scene, game::partner::Tile tile) {
  const std::string map = scene.field().mapId();
  if (care_->record().bag >= care_->cleanup().capacity()) {
    toasts_.push_back({.key = "poop_care.notice.bag_full"});
    publishToast();
    return;
  }
  if (share_ != nullptr) {
    share_->scoop = {.state = FieldPileShare::Eat::State::Asked,
                     .mapId = map,
                     .tile = tile,
                     .number = 0,
                     .size = 0};
    startPose(scene);
    return;
  }
  if (care_->cleanup().scoop(*session_, map, tile) == session::ScoopResult::Scooped) {
    startPose(scene);
    playSound();
  }
  takeNotices();
}

void FieldCare::settleScoop(FieldFeature& scene) {
  if (share_ == nullptr) {
    return;
  }
  FieldPileShare::Eat& asked = share_->scoop;
  if (asked.state == FieldPileShare::Eat::State::Granted) {
    if (care_->cleanup().scoop(*session_, asked.mapId, asked.tile, false) ==
        session::ScoopResult::Scooped) {
      playSound();
    }
    (void)poop_->store().remove(asked.mapId, asked.tile);
    asked = {};
    takeNotices();
  } else if (asked.state == FieldPileShare::Eat::State::Refused) {
    asked = {};
    toasts_.push_back({.key = "poop_care.notice.gone"});
    publishToast();
  }
  (void)scene;
}

void FieldCare::throwAway(FieldFeature& scene, const game::carer::TrashBin& bin) {
  if (care_->cleanup().throwAway(*session_, bin.id) == session::ThrowResult::Thrown) {
    scene.field().turnPlayerTo(binCentre(bin));
    playSound();
  }
  takeNotices();
}

void FieldCare::startPose(FieldFeature& scene) {
  poseSeconds_ = PoseSeconds;
  scene.field().holdForItem(game::field::ItemHold::Ground);
  if (pickupClip_) {
    scene.parts().actors.playerSceneClip.playPlayerSceneClip(pickupClip_);
  }
}

void FieldCare::endPose(FieldFeature& scene) {
  poseSeconds_ = 0.0;
  scene.field().holdForItem(game::field::ItemHold::None);
  if (pickupClip_) {
    scene.parts().actors.playerSceneClip.playPlayerSceneClip(std::nullopt);
  }
}

void FieldCare::meetResidents(FieldFeature& scene) {
  const game::carer::CarerRules* rules = care_->rules();
  const game::field::Field& field = scene.field();
  if (rules == nullptr || residents_.empty() ||
      std::ranges::none_of(rules->praise.maps, [&](const std::string& prefix) {
        return field.mapId().starts_with(prefix);
      })) {
    return;
  }
  const glm::vec3 player = field.player().position;
  for (const game::field::NpcBody& body : field.npcs().bodies()) {
    const assets::MapNpc* record = field.npcs().recordOf(body.scriptId);
    const auto position = field.npcs().positionOf(body.scriptId);
    if (record == nullptr || !position ||
        flatDistance(player, *position) > static_cast<float>(rules->praise.reach)) {
      continue;
    }
    if (const auto resident = residentOf(record->typeId)) {
      care_->cleanup().meetResident(*session_, *resident);
    }
  }
}

std::optional<std::int32_t> FieldCare::residentOf(std::int32_t npcType) const {
  if (std::ranges::contains(residents_, npcType)) {
    return npcType;
  }
  if (species_ == nullptr) {
    return std::nullopt;
  }
  const auto row = [&](std::int32_t index) {
    const auto found = std::ranges::find(species_->digimon, index, &assets::DigimonRow::index);
    return found == species_->digimon.end() ? nullptr : &*found;
  };
  const assets::DigimonRow* npc = row(npcType);
  if (npc == nullptr) {
    return std::nullopt;
  }
  const auto same = std::ranges::find_if(residents_, [&](std::int32_t species) {
    const assets::DigimonRow* resident = row(species);
    return resident != nullptr && resident->name == npc->name;
  });
  return same == residents_.end() ? std::nullopt : std::optional{*same};
}

void FieldCare::takeNotices() {
  for (const session::CareNotice& notice : care_->rewards().takeNotices()) {
    ++revision_;
    switch (notice.kind) {
    case session::CareNotice::Kind::Points:
      popup_ = notice.points;
      ++popupRevision_;
      break;
    case session::CareNotice::Kind::Kit:
      toasts_.push_back({.key = "poop_care.notice.kit"});
      break;
    case session::CareNotice::Kind::Level: {
      toasts_.push_back({.key = "poop_care.notice.level", .thing = levelKey(notice.id)});
      if (const game::carer::CarerRules* rules = care_->rules(); rules != nullptr) {
        const auto level = std::ranges::find(rules->levels, notice.id, &game::carer::Level::id);
        if (level != rules->levels.end() && level->title) {
          toasts_.push_back({.key = "poop_care.notice.title", .thing = levelKey(notice.id)});
        }
        if (level != rules->levels.end() && level->bagSize) {
          toasts_.push_back({.key = "poop_care.notice.bag_upgrade", .number = *level->bagSize});
        }
      }
      queueGiven(notice, {});
      break;
    }
    case session::CareNotice::Kind::Achievement:
      toasts_.push_back(
          {.key = "poop_care.notice.achievement", .thing = achievementKey(notice.id)});
      break;
    case session::CareNotice::Kind::PartnerAchievement:
      toasts_.push_back(
          {.key = "poop_care.notice.partner_achievement", .thing = achievementKey(notice.id)});
      break;
    case session::CareNotice::Kind::Streak:
      toasts_.push_back({.key = "poop_care.notice.streak", .number = notice.points});
      queueGiven(notice, {});
      break;
    case session::CareNotice::Kind::Praise: {
      const std::string name = speciesKey(notice.speaker);
      toasts_.push_back(
          {.key = std::format("poop_care.praise.{}.{}", notice.id, notice.variant), .name = name});
      queueGiven(notice, name);
      break;
    }
    }
  }
  publishToast();
}

void FieldCare::queueGiven(const session::CareNotice& notice, const std::string& name) {
  const screens::NameKeys names{species_, items_, nullptr};
  for (const game::carer::Given& given : notice.given) {
    Toast toast{.key = name.empty() ? "poop_care.notice.prize" : "poop_care.notice.gift",
                .name = name};
    if (given.card) {
      toast.key = name.empty() ? "poop_care.notice.prize_card" : "poop_care.notice.gift_card";
      toast.thing = speciesKey(care_->gifts().cardDigimon(*given.card));
    } else if (given.item) {
      toast.thing = names.item(given.item->item);
      toast.number = given.item->count;
    }
    toasts_.push_back(std::move(toast));
  }
  if (notice.kept) {
    toasts_.push_back({.key = "poop_care.notice.kept"});
  }
}

void FieldCare::playSound() {
  if (sound_ != nullptr && pickupSound_) {
    sound_->playSound(pickupSound_->slot, pickupSound_->sound);
  }
}

void FieldCare::show(FieldFeature& scene) {
  const bool active = care_->active();
  std::map<std::string, std::vector<glm::mat4>> drawn;
  for (const std::string& model : drawnModels_) {
    drawn[model];
  }
  drawnModels_.clear();
  if (active) {
    for (const game::carer::TrashBin& bin : bins_) {
      if (bin.on(scene.field().mapId())) {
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
  promptAt_ = glm::vec2{-1.0F};
  if (!prompt_.empty() && (pile_ || bin_ != nullptr)) {
    glm::vec3 at = pile_ ? assets::collisionCellCenter({.column = pile_->x, .row = pile_->y})
                         : binCentre(*bin_);
    at.y = scene.field().player().position.y;
    promptAt_ = scene.parts().view.camera.worldToWindowFraction(at).value_or(promptAt_);
  }
  if (active != shown_) {
    shown_ = active;
    if (active) {
      ui_->show(CareHudDocument, false);
    } else {
      ui_->hide(CareHudDocument);
    }
  }
  publish();
}

void FieldCare::publish() {
  const game::carer::CarerRules* rules = care_->rules();
  const game::carer::CarerRecord& record = care_->record();
  ui_->setSetting("poop_care.on", care_->active());
  if (rules == nullptr) {
    return;
  }
  const std::size_t level = game::carer::levelOf(*rules, record.score);
  const bool top = level + 1 >= rules->levels.size();
  ui_->setSetting("poop_care.kit", care_->gifts().hasKit());
  ui_->setSetting("poop_care.prompt", prompt_);
  ui_->setSetting("poop_care.prompt_x", static_cast<double>(promptAt_.x));
  ui_->setSetting("poop_care.prompt_y", static_cast<double>(promptAt_.y));
  ui_->setSetting("poop_care.bag", static_cast<double>(record.bag));
  ui_->setSetting("poop_care.capacity", static_cast<double>(care_->cleanup().capacity()));
  ui_->setSetting("poop_care.score", static_cast<double>(record.score));
  ui_->setSetting("poop_care.level", levelKey(rules->levels[level].id));
  ui_->setSetting("poop_care.level_index", static_cast<double>(level));
  ui_->setSetting("poop_care.level_from", static_cast<double>(rules->levels[level].from));
  ui_->setSetting("poop_care.level_next",
                  top ? -1.0 : static_cast<double>(rules->levels[level + 1].from));
  ui_->setSetting("poop_care.progress",
                  std::round(100.0 * game::carer::levelProgress(*rules, record.score)));
  ui_->setSetting("poop_care.title", game::carer::hasTitle(*rules, record));
  ui_->setSetting("poop_care.popup", static_cast<double>(popup_));
  ui_->setSetting("poop_care.popup_revision", static_cast<double>(popupRevision_));
  std::int32_t index = 0;
  for (const std::string_view id : game::carer::TamerAchievements) {
    const std::string base = std::format("poop_care.achievement.{}.", index++);
    ui_->setSetting(base + "id", std::string{id});
    ui_->setSetting(base + "held", record.achievements.contains(std::string{id}));
    ui_->setSetting(base + "partner", false);
  }
  for (const std::string_view id : game::carer::PartnerAchievements) {
    const std::string base = std::format("poop_care.achievement.{}.", index++);
    ui_->setSetting(base + "id", std::string{id});
    ui_->setSetting(base + "held", record.partner.achievements.contains(std::string{id}));
    ui_->setSetting(base + "partner", true);
  }
  ui_->setSetting("poop_care.achievement.count", static_cast<double>(index));
  index = 0;
  for (const game::carer::LegacyAward& award : record.legacy) {
    const std::string base = std::format("poop_care.legacy.{}.", index++);
    ui_->setSetting(base + "species", speciesKey(award.species));
    ui_->setSetting(base + "life", static_cast<double>(award.life));
    ui_->setSetting(base + "id", award.achievement);
  }
  ui_->setSetting("poop_care.legacy.count", static_cast<double>(index));
  ui_->setSetting("poop_care.revision", static_cast<double>(revision_));
}

void FieldCare::publishToast() {
  const bool shown = !toasts_.empty();
  if (shown && toastSeconds_ <= 0.0) {
    toastSeconds_ = ToastSeconds;
    const Toast& toast = toasts_.front();
    ui_->setSetting("poop_care.toast.key", toast.key);
    ui_->setSetting("poop_care.toast.name", toast.name);
    ui_->setSetting("poop_care.toast.thing", toast.thing);
    ui_->setSetting("poop_care.toast.number", static_cast<double>(toast.number));
    ui_->setSetting("poop_care.toast.revision", static_cast<double>(++toastRevision_));
  }
  ui_->setSetting("poop_care.toast.shown", shown);
}

std::string FieldCare::speciesKey(std::int32_t species) const {
  if (species_ == nullptr) {
    return {};
  }
  const auto found = std::ranges::find(species_->digimon, species, &assets::DigimonRow::index);
  return found == species_->digimon.end() ? std::string{} : speciesKey(found->id);
}

std::string FieldCare::speciesKey(std::string_view id) const {
  return screens::NameKeys{species_, items_, nullptr}.species(id);
}

} // namespace dwe::app
