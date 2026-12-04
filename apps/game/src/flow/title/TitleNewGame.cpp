#include "flow/title/TitleNewGame.hpp"

#include <dwe/core/log.hpp>
#include <dwe/ruleset/ruleset.hpp>
#include <dwe/ruleset/ruleset_values.hpp>
#include <dwe/screens/screen_settings.hpp>

#include <algorithm>
#include <random>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "common.hpp"
#include "core/ui/Messages.hpp"
#include "flow/title/TitleDocuments.hpp"
#include "flow/title/TitleMenu.hpp"

namespace dwe::app {
namespace {

std::uint64_t randomSeed() {
  std::random_device device;
  return (std::uint64_t{device()} << 32U) | device();
}

// The game pack's ruleset with the Ultimate to Mega step, which the new game's rules offer when the
// packs have it.
constexpr std::string_view MegaRuleset = "oculto_mega";
// The ruleset of every species as a partner (apps/docs/modules/game/extra-evolutions.md), which the
// new game's rules offer, on, when the packs have it.
constexpr std::string_view AllSpeciesRuleset = "todas";

bool hasRuleset(const assets::VirtualFileSystem& files, std::string_view id) {
  const std::vector<std::string> ids = ruleset::listRulesets(files);
  return std::ranges::find(ids, id) != ids.end();
}

} // namespace

TitleNewGame::TitleNewGame(const assets::VirtualFileSystem& files, const Options& options,
                           ui::Ui& ui, game::modes::ModeCatalog modes, TitleMenu& menu,
                           std::optional<PlayStart>& start)
    : ui_(&ui), modes_(std::move(modes)), randomizer_(ui),
      config_{.fixedSeed = options.seed,
              .megaOffered = hasRuleset(files, MegaRuleset),
              .allOffered = hasRuleset(files, AllSpeciesRuleset)},
      ends_{.menu = menu, .start = start} {}

void TitleNewGame::begin(std::optional<PlayStart> start) {
  if (!start || start->load || !config_.asksRules) {
    ends_.start = std::move(start);
    return;
  }
  pending_ = std::move(start);
  ui_->hide(MainMenuDocument);
  ui_->hide(SaveSlotsDocument);
  if (modes_.asks()) {
    screens::publish(*ui_, modes_.settings(), "new_game_mode.revision");
    ui_->show(NewGameModeDocument, true);
    return;
  }
  if (const game::modes::GameMode* mode = modes_.catalog().defaultMode()) {
    chooseMode(mode->id);
    return;
  }
  showRules();
}

void TitleNewGame::chooseRules(const ui::UiValue& ruleset) {
  const std::string* id = std::get_if<std::string>(&ruleset);
  ui_->hide(NewGameRulesDocument);
  if (pending_ && id != nullptr) {
    pending_->rulesetId = *id;
    finish();
  }
}

void TitleNewGame::pickMode(const ui::UiValue& mode) {
  const std::string* id = std::get_if<std::string>(&mode);
  if (pending_ && id != nullptr) {
    ui_->hide(NewGameModeDocument);
    chooseMode(*id);
  }
}

void TitleNewGame::back(std::string_view document) {
  ui_->hide(document);
  cancel();
}

void TitleNewGame::randomizerAction(const ui::UiValue& action) {
  const std::string* step = std::get_if<std::string>(&action);
  if (step == nullptr || !pending_ || !randomizer_.shown()) {
    return;
  }
  switch (randomizer_.act(*step)) {
  case NewGameRandomizer::Outcome::Changed:
    return;
  case NewGameRandomizer::Outcome::Start: {
    const game::randomizer::RunSettings& run = randomizer_.run();
    if (run.active()) {
      pending_->randomizer = run;
      core::logInfo(messages::RandomizedRun, game::randomizer::runCode(run));
    }
    ends_.start = std::exchange(pending_, std::nullopt);
    return;
  }
  case NewGameRandomizer::Outcome::Back:
    cancel();
    return;
  }
}

void TitleNewGame::chooseMode(std::string_view mode) {
  if (modes_.choose(mode, *pending_) == NewGameModes::Next::Start) {
    finish();
    return;
  }
  showRules();
}

void TitleNewGame::showRules() {
  screens::publish(*ui_,
                   {{.name = "new_game_rules.mega", .value = config_.megaOffered},
                    {.name = "new_game_rules.all", .value = config_.allOffered}},
                   "new_game_rules.revision");
  ui_->show(NewGameRulesDocument, true);
}

void TitleNewGame::finish() {
  const game::modes::GameMode* mode =
      pending_ && pending_->modeId ? modes_.catalog().find(*pending_->modeId) : nullptr;
  if (mode == nullptr || !mode->randomizer || !config_.asksRandomizer) {
    ends_.start = std::exchange(pending_, std::nullopt);
    return;
  }
  randomizer_.open(config_.fixedSeed ? *config_.fixedSeed : randomSeed());
}

void TitleNewGame::cancel() {
  pending_.reset();
  ends_.menu.back();
}

} // namespace dwe::app
