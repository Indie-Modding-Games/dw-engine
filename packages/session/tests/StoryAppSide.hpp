#pragma once

#include <GameSession.hpp>
#include <PartnerRoutines.hpp>
#include <SaveAutosave.hpp>
#include <StoryAdapter.hpp>
#include <StoryBattle.hpp>
#include <StoryDialogue.hpp>
#include <StoryScenes.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

// The app's side of the story for the story tests: it takes the battles, screens and partner scenes
// the story asks for and ends each one, records the story's map changes and enters the new map,
// and can confirm every text box.
namespace story_stages {

using dwe::game::story::BattleOutcome;
using dwe::session::StoryScreen;

struct MapChange {
  std::int32_t map = 0;
  std::int32_t exit = 0;

  friend bool operator==(const MapChange&, const MapChange&) = default;
};

// What the app saw and answered.
struct AppLog {
  std::vector<MapChange> mapChanges;
  std::vector<dwe::game::story::ScriptedBattle> battles;
  std::vector<StoryScreen> screens;
  std::vector<dwe::game::story::PartnerScene> partnerScenes;
  std::vector<dwe::game::save::AutosaveReason> autosaves;
  bool gameEnded = false;
};

class StoryAppSide {
public:
  // The outcome the next battles the story asks for end with.
  void answerBattlesWith(BattleOutcome outcome) { battleOutcome_ = outcome; }
  // Presses confirm on every other frame: a text box goes on and a choice takes its first option.
  void confirmTexts(bool confirm) { confirmTexts_ = confirm; }

  // The option of every choice instead of the first one, from 0.
  void pickOption(std::int64_t option) { pickedOption_ = option; }
  // The item the player picks when the story asks for one; none backs out of the menu.
  void giveItem(std::int32_t item) { givenItem_ = item; }

  // Where the story's map changes go (StoryFieldLink::setMapChangeTarget).
  [[nodiscard]] dwe::session::StoryMapChangeTarget mapChangeTarget() {
    return [this](std::int32_t map, std::int32_t exit, bool /*showName*/) {
      log_.mapChanges.push_back({.map = map, .exit = exit});
      entering_ = map;
      return true;
    };
  }

  // The map a map change waits to enter.
  [[nodiscard]] std::optional<std::int32_t> entering() const { return entering_; }

  // One frame of the app, after the session's tick.
  void answer(dwe::session::StoryAdapter& story, dwe::session::StoryScenes& scenes,
              dwe::session::GameSession& session) {
    if (confirmTexts_ && (++frames_ % 2) == 0) {
      const bool picks = pickedOption_ && story.dialogue().optionCount() > *pickedOption_;
      story.dialogue().press({.confirm = !picks, .clicked = picks ? pickedOption_ : std::nullopt},
                             false);
    }
    if (const auto entered = std::exchange(entering_, std::nullopt)) {
      story.field().mapEntered(*entered);
    }
    answerScenes(story, scenes);
    if (auto autosave = session.autosave().takeAutosaved()) {
      log_.autosaves.insert(log_.autosaves.end(), autosave->reasons.begin(),
                            autosave->reasons.end());
    }
  }

  [[nodiscard]] const AppLog& log() const { return log_; }
  void clearLog() { log_ = {}; }

private:
  // What DiscardMenu writes for a picked item.
  void pickItem(dwe::session::StoryAdapter& story) const {
    constexpr std::int32_t PickedItemVariable = 254;
    constexpr std::int32_t NothingPickedTrigger = 3;
    if (givenItem_) {
      REQUIRE(story.state().setVariable(PickedItemVariable, *givenItem_).has_value());
      REQUIRE(story.state().setTrigger(NothingPickedTrigger, false).has_value());
    }
  }

  void answerScenes(dwe::session::StoryAdapter& story, dwe::session::StoryScenes& scenes) {
    if (auto battle = scenes.requests().takeBattleRequest()) {
      log_.battles.push_back(*battle);
      scenes.requests().battleFinished(battleOutcome_);
    }
    if (auto screen = scenes.requests().takeScreenRequest()) {
      log_.screens.push_back(screen->screen);
      if (screen->screen == StoryScreen::DiscardItem) {
        pickItem(story);
      }
      if (screen->waits) {
        scenes.screenClosed();
      }
    }
    if (auto scene = scenes.requests().takePartnerScene()) {
      log_.partnerScenes.push_back(scene->scene);
      scenes.partnerSceneFinished();
    }
    log_.gameEnded = log_.gameEnded || scenes.requests().takeGameEnded();
  }

  BattleOutcome battleOutcome_ = BattleOutcome::Victory;
  bool confirmTexts_ = false;
  std::optional<std::int64_t> pickedOption_;
  std::optional<std::int32_t> givenItem_;
  std::uint64_t frames_ = 0;
  std::optional<std::int32_t> entering_;
  AppLog log_;
};

} // namespace story_stages
