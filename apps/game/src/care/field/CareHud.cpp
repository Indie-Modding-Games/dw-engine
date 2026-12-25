#include "care/field/CareHud.hpp"

#include <Carer.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <utility>
#include <vector>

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

void CareHud::show(const session::PoopCareAdapter& care, const CareMarks& marks) {
  const bool active = care.active();
  if (active != shown_) {
    shown_ = active;
    if (active) {
      ui_->show(CareHudDocument, false);
    } else {
      ui_->hide(CareHudDocument);
    }
  }
  toasts_.setCovered(ui_->hasModal());
  publish(care, marks);
}

void CareHud::publish(const session::PoopCareAdapter& care, const CareMarks& marks) {
  const game::carer::CarerRules* rules = care.rules();
  const game::carer::CarerRecord& record = care.record();
  ui_->setSetting("poop_care.on", care.active());
  if (rules == nullptr) {
    return;
  }
  const std::size_t level = game::carer::levelOf(*rules, record.score);
  const bool top = level + 1 >= rules->levels.size();
  ui_->setSetting("poop_care.kit", care.gifts().hasKit());
  ui_->setSetting("poop_care.prompt", marks.prompt);
  ui_->setSetting("poop_care.prompt_x", static_cast<double>(marks.promptAt.x));
  ui_->setSetting("poop_care.prompt_y", static_cast<double>(marks.promptAt.y));
  ui_->setSetting("poop_care.hint", marks.hint.kind);
  ui_->setSetting("poop_care.hint_x", static_cast<double>(marks.hint.at.x));
  ui_->setSetting("poop_care.hint_y", static_cast<double>(marks.hint.at.y));
  ui_->setSetting("poop_care.hint_angle", std::round(static_cast<double>(marks.hint.angle)));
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
  publishNext(*rules, record, level);
  ui_->setSetting("poop_care.revision", static_cast<double>(notices_.counts().revision));
}

void CareHud::publishProgress(const std::string& base,
                              std::optional<game::carer::AchievementProgress> progress) {
  ui_->setSetting(base + "progress", progress ? static_cast<double>(progress->progress) : -1.0);
  ui_->setSetting(base + "goal", progress ? static_cast<double>(progress->goal) : -1.0);
}

void CareHud::publishPrize(const std::string& base, const game::carer::Prize* prize) {
  const std::vector<game::carer::ItemCount> none;
  const auto& items = prize != nullptr ? prize->items : none;
  for (std::size_t index = 0; index < items.size(); ++index) {
    const std::string item = std::format("{}{}.", base, index);
    ui_->setSetting(item + "name", notices_.itemKey(items[index].item));
    ui_->setSetting(item + "count", static_cast<double>(items[index].count));
  }
  ui_->setSetting(base + "count", static_cast<double>(items.size()));
  ui_->setSetting(base + "gifts",
                  prize != nullptr ? static_cast<double>(prize->gifts.size()) : 0.0);
  ui_->setSetting(base + "bits", prize != nullptr ? static_cast<double>(prize->bits) : 0.0);
  ui_->setSetting(base + "happiness",
                  prize != nullptr ? static_cast<double>(prize->happiness) : 0.0);
}

void CareHud::publishNext(const game::carer::CarerRules& rules,
                          const game::carer::CarerRecord& record, std::size_t level) {
  ui_->setSetting("poop_care.streak", static_cast<double>(record.cleanStreak));
  const auto streak = std::ranges::find_if(rules.streaks, [&](const game::carer::Streak& next) {
    return next.days > record.cleanStreak;
  });
  ui_->setSetting("poop_care.streak_next",
                  streak == rules.streaks.end() ? -1.0 : static_cast<double>(streak->days));
  const bool top = level + 1 >= rules.levels.size();
  const game::carer::Level* next = top ? nullptr : &rules.levels[level + 1];
  ui_->setSetting("poop_care.next_reward.level", next != nullptr ? hudLevelKey(next->id) : "");
  publishPrize("poop_care.next_reward.", next != nullptr ? &next->prize : nullptr);
  ui_->setSetting("poop_care.next_reward.bag_size",
                  next != nullptr ? static_cast<double>(next->bagSize.value_or(0)) : 0.0);
  ui_->setSetting("poop_care.next_reward.title", next != nullptr && next->title);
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
    publishPrize(base + "reward.", game::carer::achievementReward(rules, id));
  }
  for (const std::string_view id : game::carer::PartnerAchievements) {
    const std::string base = std::format("poop_care.achievement.{}.", index++);
    ui_->setSetting(base + "id", std::string{id});
    ui_->setSetting(base + "held", record.partner.achievements.contains(std::string{id}));
    ui_->setSetting(base + "partner", true);
    publishProgress(base, game::carer::achievementProgress(rules, record, id));
    publishPrize(base + "reward.", game::carer::achievementReward(rules, id));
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
