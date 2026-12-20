#include "care/field/CareNotices.hpp"

#include <Carer.hpp>
#include <NameKeys.hpp>

#include <algorithm>
#include <format>
#include <utility>

namespace dwe::app {

namespace {

std::string noticeLevelKey(std::string_view id) {
  return std::format("poop_care.level.{}", id);
}

std::string achievementKey(std::string_view id) {
  return std::format("poop_care.achievement.{}.name", id);
}

void toastLevel(const session::PoopCareAdapter& care, const session::CareNotice& notice,
                CareToasts& toasts) {
  toasts.push({.key = "poop_care.notice.level", .thing = noticeLevelKey(notice.id)});
  if (const game::carer::CarerRules* rules = care.rules(); rules != nullptr) {
    const auto level = std::ranges::find(rules->levels, notice.id, &game::carer::Level::id);
    if (level != rules->levels.end() && level->title) {
      toasts.push({.key = "poop_care.notice.title", .thing = noticeLevelKey(notice.id)});
    }
    if (level != rules->levels.end() && level->bagSize) {
      toasts.push({.key = "poop_care.notice.bag_upgrade", .number = *level->bagSize});
    }
  }
}

} // namespace

void CareNotices::take(session::PoopCareAdapter& care, CareToasts& toasts) {
  for (const session::CareNotice& notice : care.rewards().takeNotices()) {
    ++counts_.revision;
    switch (notice.kind) {
    case session::CareNotice::Kind::Points:
      counts_.popup = notice.points;
      ++counts_.popupRevision;
      break;
    case session::CareNotice::Kind::Kit:
      toasts.push({.key = "poop_care.notice.kit"});
      break;
    case session::CareNotice::Kind::Level:
      toastLevel(care, notice, toasts);
      queueGiven(care, notice, {}, toasts);
      break;
    case session::CareNotice::Kind::Achievement:
      toasts.push({.key = "poop_care.notice.achievement", .thing = achievementKey(notice.id)});
      queueGiven(care, notice, {}, toasts);
      break;
    case session::CareNotice::Kind::PartnerAchievement:
      toasts.push(
          {.key = "poop_care.notice.partner_achievement", .thing = achievementKey(notice.id)});
      queueGiven(care, notice, {}, toasts);
      break;
    case session::CareNotice::Kind::Streak:
      toasts.push({.key = "poop_care.notice.streak", .number = notice.points});
      queueGiven(care, notice, {}, toasts);
      break;
    case session::CareNotice::Kind::Praise: {
      const std::string name = speciesKey(notice.speaker);
      toasts.push(
          {.key = std::format("poop_care.praise.{}.{}", notice.id, notice.variant), .name = name});
      queueGiven(care, notice, name, toasts);
      break;
    }
    }
  }
  toasts.publish();
}

void CareNotices::queueGiven(session::PoopCareAdapter& care, const session::CareNotice& notice,
                             const std::string& name, CareToasts& toasts) const {
  const screens::NameKeys names{species_, items_, nullptr};
  for (const game::carer::Given& given : notice.given) {
    CareToast toast{.key = name.empty() ? "poop_care.notice.prize" : "poop_care.notice.gift",
                    .name = name};
    if (given.card) {
      toast.key = name.empty() ? "poop_care.notice.prize_card" : "poop_care.notice.gift_card";
      toast.thing = speciesKey(care.gifts().cardDigimon(*given.card));
    } else if (given.item) {
      toast.thing = names.item(given.item->item);
      toast.number = given.item->count;
    }
    toasts.push(std::move(toast));
  }
  if (notice.bits > 0) {
    toasts.push({.key = "poop_care.notice.prize_bits", .number = notice.bits});
  }
  if (notice.kept) {
    toasts.push({.key = "poop_care.notice.kept"});
  }
}

std::string CareNotices::speciesKey(std::int32_t species) const {
  if (species_ == nullptr) {
    return {};
  }
  const auto found = std::ranges::find(species_->digimon, species, &assets::DigimonRow::index);
  return found == species_->digimon.end() ? std::string{} : speciesKey(found->id);
}

std::string CareNotices::speciesKey(std::string_view id) const {
  return screens::NameKeys{species_, items_, nullptr}.species(id);
}

std::string CareNotices::itemKey(std::string_view id) const {
  return screens::NameKeys{species_, items_, nullptr}.item(id);
}

} // namespace dwe::app
