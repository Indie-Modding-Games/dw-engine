#include "care/field/CareHud.hpp"

#include <Carer.hpp>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <utility>

namespace dwe::app {

namespace {

std::string hudLevelKey(std::string_view id) {
  return std::format("poop_care.level.{}", id);
}

} // namespace

void CareHud::toast(CareToast toast) {
  toasts_.push(std::move(toast));
  toasts_.publish();
}

void CareHud::show(const session::PoopCareAdapter& care, const std::string& prompt,
                   glm::vec2 promptAt) {
  const bool active = care.active();
  if (active != shown_) {
    shown_ = active;
    if (active) {
      ui_->show(CareHudDocument, false);
    } else {
      ui_->hide(CareHudDocument);
    }
  }
  publish(care, prompt, promptAt);
}

void CareHud::publish(const session::PoopCareAdapter& care, const std::string& prompt,
                      glm::vec2 promptAt) {
  const game::carer::CarerRules* rules = care.rules();
  const game::carer::CarerRecord& record = care.record();
  ui_->setSetting("poop_care.on", care.active());
  if (rules == nullptr) {
    return;
  }
  const std::size_t level = game::carer::levelOf(*rules, record.score);
  const bool top = level + 1 >= rules->levels.size();
  ui_->setSetting("poop_care.kit", care.gifts().hasKit());
  ui_->setSetting("poop_care.prompt", prompt);
  ui_->setSetting("poop_care.prompt_x", static_cast<double>(promptAt.x));
  ui_->setSetting("poop_care.prompt_y", static_cast<double>(promptAt.y));
  ui_->setSetting("poop_care.bag", static_cast<double>(record.bag));
  ui_->setSetting("poop_care.capacity", static_cast<double>(care.cleanup().capacity()));
  ui_->setSetting("poop_care.score", static_cast<double>(record.score));
  ui_->setSetting("poop_care.level", hudLevelKey(rules->levels[level].id));
  ui_->setSetting("poop_care.level_index", static_cast<double>(level));
  ui_->setSetting("poop_care.level_from", static_cast<double>(rules->levels[level].from));
  ui_->setSetting("poop_care.level_next",
                  top ? -1.0 : static_cast<double>(rules->levels[level + 1].from));
  ui_->setSetting("poop_care.progress",
                  std::round(100.0 * game::carer::levelProgress(*rules, record.score)));
  ui_->setSetting("poop_care.title", game::carer::hasTitle(*rules, record));
  ui_->setSetting("poop_care.popup", static_cast<double>(notices_.counts().popup));
  ui_->setSetting("poop_care.popup_revision", static_cast<double>(notices_.counts().popupRevision));
  publishRecord(*rules, record);
  ui_->setSetting("poop_care.revision", static_cast<double>(notices_.counts().revision));
}

void CareHud::publishProgress(const std::string& base,
                              std::optional<game::carer::AchievementProgress> progress) {
  ui_->setSetting(base + "progress", progress ? static_cast<double>(progress->progress) : -1.0);
  ui_->setSetting(base + "goal", progress ? static_cast<double>(progress->goal) : -1.0);
}

void CareHud::publishRecord(const game::carer::CarerRules& rules,
                            const game::carer::CarerRecord& record) {
  std::int32_t index = 0;
  for (const std::string_view id : game::carer::TamerAchievements) {
    const std::string base = std::format("poop_care.achievement.{}.", index++);
    ui_->setSetting(base + "id", std::string{id});
    ui_->setSetting(base + "held", record.achievements.contains(std::string{id}));
    ui_->setSetting(base + "partner", false);
    publishProgress(base, game::carer::achievementProgress(rules, record, id));
  }
  for (const std::string_view id : game::carer::PartnerAchievements) {
    const std::string base = std::format("poop_care.achievement.{}.", index++);
    ui_->setSetting(base + "id", std::string{id});
    ui_->setSetting(base + "held", record.partner.achievements.contains(std::string{id}));
    ui_->setSetting(base + "partner", true);
    publishProgress(base, game::carer::achievementProgress(rules, record, id));
  }
  ui_->setSetting("poop_care.achievement.count", static_cast<double>(index));
  index = 0;
  for (const game::carer::LegacyAward& award : record.legacy) {
    const std::string base = std::format("poop_care.legacy.{}.", index++);
    ui_->setSetting(base + "species", notices_.speciesKey(award.species));
    ui_->setSetting(base + "life", static_cast<double>(award.life));
    ui_->setSetting(base + "id", award.achievement);
  }
  ui_->setSetting("poop_care.legacy.count", static_cast<double>(index));
}

} // namespace dwe::app
