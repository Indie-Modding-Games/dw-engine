#include "MedalGridPublisher.hpp"

#include <MedalsAdapter.hpp>
#include <Ui.hpp>

#include <cstdint>
#include <format>
#include <string>
#include <string_view>
#include <vector>

#include "MedalGridSettings.hpp"

namespace dwe::app {

namespace {

using collection_settings::medalKey;

void publishMedal(ui::Ui& ui, std::size_t at, const assets::MedalEntry& medal) {
  ui.setSetting(medalKey(at, "name"), medal.name);
  for (std::size_t line = 0; line < medal.description.size(); ++line) {
    ui.setSetting(medalKey(at, std::format("line.{}", line)), medal.description.at(line));
  }
  ui.setSetting(medalKey(at, "picture"),
                medal.picture.empty() ? std::string{} : "/" + medal.picture);
  ui.setSetting(medalKey(at, "added"), medal.added);
  ui.setSetting(medalKey(at, "hidden"), medal.hidden);
  ui.setSetting(medalKey(at, "hint"), medal.hint);
  ui.setSetting(medalKey(at, "index"), static_cast<double>(medal.added ? -1 : medal.index));
}

// "name=done/goal,..." rows, as the medals page reads them.
void appendRow(std::string& text, std::string_view name, std::int64_t done, std::int64_t goal) {
  text += std::format("{}{}={}/{}", text.empty() ? "" : ",", name, done, goal);
}

std::string progressText(const std::vector<game::collections::AwardGoal>& goals) {
  std::string text;
  for (const game::collections::AwardGoal& goal : goals) {
    appendRow(text, game::collections::awardKindName(goal.kind), goal.progress.done,
              goal.progress.goal);
  }
  return text;
}

std::string tierText(const std::vector<session::TierGoal>& tiers) {
  std::string text;
  for (const session::TierGoal& tier : tiers) {
    appendRow(text, tier.id, tier.count, tier.at);
  }
  return text;
}

void publishGoals(ui::Ui& ui, std::size_t at, const session::MedalGoals& goals) {
  ui.setSetting(medalKey(at, "progress"), progressText(goals.conditions));
  ui.setSetting(medalKey(at, "tiers"), tierText(goals.tiers));
  ui.setSetting(medalKey(at, "tint"), goals.tint);
}

} // namespace

void publishMedalGrid(ui::Ui& ui, const session::MedalsAdapter* medals,
                      const session::GameSession* session) {
  const auto* table = medals != nullptr && medals->table() ? &*medals->table() : nullptr;
  const std::size_t count = table != nullptr ? table->medals.size() : 0;
  for (std::size_t at = 0; at < count; ++at) {
    publishMedal(ui, at, table->medals[at]);
    publishGoals(ui, at,
                 session != nullptr ? medals->goalsOf(*session, at) : session::MedalGoals{});
  }
  ui.setSetting(collection_settings::MedalCount, static_cast<double>(count));
  publishMedalsHeld(ui, medals);
}

void publishMedalsHeld(ui::Ui& ui, const session::MedalsAdapter* medals) {
  std::string held;
  if (medals != nullptr && medals->table()) {
    for (const assets::MedalEntry& medal : medals->table()->medals) {
      held += held.empty() ? "" : ",";
      held += medals->holds(medal) ? "1" : "0";
    }
  }
  ui.setSetting(collection_settings::MedalsHeld, held);
}

} // namespace dwe::app
