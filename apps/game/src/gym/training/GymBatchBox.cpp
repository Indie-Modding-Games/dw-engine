#include "GymBatchBox.hpp"

#include <CoreLog.hpp>
#include <LocalizationCatalog.hpp>
#include <PartnerState.hpp>
#include <ScreenSettings.hpp>

#include <array>
#include <utility>
#include <variant>

#include "flow/title/TitleDocuments.hpp"
#include "save_flow.hpp"

namespace dwe::app {
namespace {

using game::partner::Condition;

std::string_view batchStopReason(GymBatchStop why) {
  switch (why) {
  case GymBatchStop::Cancelled:
    return "the session was cancelled";
  case GymBatchStop::MapChanged:
    return "the map changed";
  case GymBatchStop::PartnerUnfit:
    return "the partner is tired, sulking, injured or sick";
  case GymBatchStop::WalkedAway:
    return "the player walked away from the machine";
  case GymBatchStop::PartnerFirst:
    return "the player sees to the partner first";
  case GymBatchStop::None:
    break;
  }
  return "no reason";
}

struct ConditionName {
  Condition condition;
  std::string_view key;
};

constexpr std::array ConditionNames{
    ConditionName{Condition::Hungry, "partner_menu.condition.hungry"},
    ConditionName{Condition::NeedsToilet, "partner_menu.condition.needs_toilet"},
    ConditionName{Condition::Sleepy, "partner_menu.condition.sleepy"},
    ConditionName{Condition::Tired, "partner_menu.condition.tired"},
    ConditionName{Condition::Sulking, "partner_menu.condition.sulking"},
    ConditionName{Condition::Injured, "partner_menu.condition.injured"},
    ConditionName{Condition::Sick, "partner_menu.condition.sick"},
};

std::string namesOf(const game::partner::Conditions& shows) {
  std::string names;
  for (const ConditionName& name : ConditionNames) {
    if (shows.has(name.condition)) {
      names += (names.empty() ? "" : " \u00b7 ") + localization::tr(name.key);
    }
  }
  return names;
}

} // namespace

std::optional<std::string> GymBatchBox::next(const GymBatchMoment& moment) {
  const int left = batch_.left();
  const bool asked = !batch_.asks().none();
  auto course = batch_.next(moment);
  if (left > 0 && batch_.left() == 0 && !course) {
    core::logInfo("gym: the batch stops with {} sessions left: {}", left,
                  batchStopReason(batch_.stopped()));
    hide();
    if (batch_.stopped() == GymBatchStop::PartnerUnfit) {
      show("gym.batch.stopped", gymBatchUnfit(moment.conditions), false);
    }
  }
  if (!asked && !batch_.asks().none()) {
    core::logInfo("gym: the batch asks about the partner's needs");
    show("gym.batch.ask", batch_.asks(), true);
  }
  return course;
}

bool GymBatchBox::answerDialog(const ui::UiValue& answer) {
  if (!shown_) {
    return false;
  }
  hide();
  const bool* yes = std::get_if<bool>(&answer);
  const bool trainOn = yes != nullptr && *yes;
  if (!batch_.asks().none()) {
    core::logInfo("gym: the player {}",
                  trainOn ? "trains on" : "sees to the partner first; the batch ends");
  }
  batch_.answer(trainOn);
  return true;
}

void GymBatchBox::show(std::string_view text, const game::partner::Conditions& shows,
                       bool question) {
  const std::array arguments{
      localization::TextArgument{.name = "needs", .value = namesOf(shows)},
      localization::TextArgument{.name = "done", .value = std::to_string(batch_.count().done)},
      localization::TextArgument{.name = "total", .value = std::to_string(batch_.count().total)}};
  screens::publish(*desc_->ui,
                   dialogSettings({.text = std::string{text},
                                   .file = localization::tr("gym.batch.count", arguments),
                                   .question = question,
                                   .startOnYes = false}),
                   "dialog.revision");
  desc_->ui->show(DialogDocument, true);
  shown_ = true;
}

void GymBatchBox::hide() {
  if (std::exchange(shown_, false)) {
    desc_->ui->hide(DialogDocument);
  }
}

} // namespace dwe::app
