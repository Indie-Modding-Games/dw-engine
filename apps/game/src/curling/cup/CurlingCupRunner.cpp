#include "CurlingCupRunner.hpp"

#include <CollectionRecord.hpp>
#include <CoreLog.hpp>
#include <CurlingAdapter.hpp>
#include <FieldFeature.hpp>
#include <GameSession.hpp>
#include <StoryAdapter.hpp>
#include <TournamentAdapter.hpp>
#include <Ui.hpp>

#include <algorithm>
#include <format>
#include <string>

#include "curling/match/CurlingHud.hpp"
#include "curling/match/CurlingScreen.hpp"

namespace dwe::app {

namespace {

// The rink and the exit the story's match arrives by (script 131, frzl17).
constexpr std::string_view RinkMap = "frzl17";
constexpr std::int32_t RinkExit = 1;
// Section 0x33 of script 131 starts the story's match on that exit's cell while this variable is
// not 0: the cup's trip holds it at 0 and puts it back afterwards.
constexpr std::int32_t RinkStepVariable = 113;
constexpr double StandingsSeconds = 4.0;

std::string cupSetting(std::string_view name) {
  return std::format("curling_cup.{}", name);
}

} // namespace

bool CurlingCupRunner::playable() const {
  return desc_.curling != nullptr && desc_.curling->enabled() && desc_.screen != nullptr;
}

void CurlingCupRunner::queue(std::string_view cup) {
  const auto cups = desc_.tournament->tables().cups();
  const auto found = std::ranges::find(cups, cup, &game::collections::CupDefinition::id);
  if (found == cups.end() || found->game != game::collections::CupGame::Curling || busy()) {
    core::logWarning("[collections] curling cup {} cannot be played now", cup);
    return;
  }
  cup_ = found->id;
  cupName_ = found->name;
  run_.emplace(found->curling.value_or(game::collections::CurlingCupRules{}));
  step_ = Step::Queued;
  core::logInfo("[collections] curling cup {} entered at the counter: {} teams", cup_,
                run_->teams());
}

void CurlingCupRunner::tick(FieldFeature& scene, bool free, double seconds) {
  const std::string& map = scene.field().terrain().mapId();
  switch (step_) {
  case Step::Idle:
  case Step::Playing:
    break;
  case Step::Queued:
    if (free) {
      leave(scene);
    }
    break;
  case Step::ToRink:
    if (free && map == RinkMap) {
      startMatch(scene);
    }
    break;
  case Step::Standings:
    wait_ -= seconds;
    if (wait_ <= 0.0) {
      desc_.ui->hide(CurlingHudDocument);
      if (run_->over()) {
        finish(scene);
      } else {
        startMatch(scene);
      }
    }
    break;
  case Step::Back:
    if (free && map == origin_) {
      desc_.ui->setSetting(cupSetting("shown"), false);
      step_ = Step::Idle;
    }
    break;
  }
}

void CurlingCupRunner::leave(FieldFeature& scene) {
  origin_ = scene.field().terrain().mapId();
  game::story::StoryState& story = desc_.story->state();
  if (auto held = story.variable(RinkStepVariable); held) {
    rinkStep_ = *held;
    (void)story.setVariable(RinkStepVariable, 0);
  }
  step_ = Step::ToRink;
  scene.field().transition().startScriptedMapChange(
      {.map = std::string{RinkMap}, .exit = RinkExit, .trigger = 0}, true);
}

void CurlingCupRunner::startMatch(FieldFeature& scene) {
  const auto rival = run_->dueRival();
  const auto opponent = rival.value_or(1) % 2 == 1 ? game::curling::Opponent::Penguinmon
                                                   : game::curling::Opponent::MetalMamemon;
  publish(false);
  if (!rival || !desc_.screen->start(scene, CurlingCupMatch{.opponent = opponent,
                                                            .done = [this](const auto& scores) {
                                                              matchOver(scores);
                                                            }})) {
    finish(scene);
    return;
  }
  step_ = Step::Playing;
}

void CurlingCupRunner::matchOver(const std::array<std::int32_t, 2>& scores) {
  run_->matchOver(scores[0], scores[1]);
  run_->settleOthers([this](std::int32_t limit) { return desc_.session->random().below(limit); });
  publish(true);
  desc_.ui->show(CurlingHudDocument, false);
  wait_ = StandingsSeconds;
  step_ = Step::Standings;
}

void CurlingCupRunner::finish(FieldFeature& scene) {
  const bool won = run_->won();
  if (won && desc_.record != nullptr) {
    desc_.record->markCupWon(cup_);
  }
  core::logInfo("[collections] curling cup {} over: {}", cup_, won ? "won" : "not won");
  if (rinkStep_) {
    (void)desc_.story->state().setVariable(RinkStepVariable, *rinkStep_);
    rinkStep_.reset();
  }
  desc_.ui->setSetting(cupSetting("shown"), false);
  desc_.ui->setSetting(cupSetting("standings"), false);
  step_ = Step::Back;
  scene.field().transition().startScriptedMapChange({.map = origin_, .exit = 0, .trigger = 0},
                                                    true);
}

void CurlingCupRunner::publish(bool standings) const {
  ui::Ui& ui = *desc_.ui;
  ui.setSetting(cupSetting("shown"), true);
  ui.setSetting(cupSetting("standings"), standings);
  ui.setSetting(cupSetting("name"), cupName_);
  ui.setSetting(cupSetting("match"),
                static_cast<double>(run_->matchesPlayed() + (standings ? 0 : 1)));
  ui.setSetting(cupSetting("matches"), static_cast<double>(run_->matchesInAll()));
  const auto table = run_->standings();
  ui.setSetting(cupSetting("rows"), static_cast<double>(table.size()));
  for (std::size_t row = 0; row < table.size(); ++row) {
    ui.setSetting(cupSetting(std::format("row.{}.team", row)),
                  static_cast<double>(table[row].team));
    ui.setSetting(cupSetting(std::format("row.{}.won", row)), static_cast<double>(table[row].won));
    ui.setSetting(cupSetting(std::format("row.{}.points", row)),
                  static_cast<double>(table[row].points));
  }
  std::string result;
  if (standings) {
    result = run_->over() ? (run_->won() ? "champion" : "out") : "next";
  }
  ui.setSetting(cupSetting("result"), result);
  ui.setSetting(cupSetting("next"), static_cast<double>(run_->dueRival().value_or(0)));
}

} // namespace dwe::app
