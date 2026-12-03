#pragma once

#include <dwe/game/save/autosave.hpp>
#include <dwe/game/story/dialogue.hpp>
#include <dwe/game/story/partner_routines.hpp>
#include <dwe/game/story/story_battle.hpp>
#include <dwe/session/game_session.hpp>
#include <dwe/session/story_adapter.hpp>
#include <dwe/session/story_scenes.hpp>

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

  // Where the story's map changes go (StoryAdapter::setMapChangeTarget).
  [[nodiscard]] dwe::session::StoryMapChangeTarget mapChangeTarget() {
    return [this](std::int32_t map, std::int32_t exit, bool /*showName*/) {
      log_.mapChanges.push_back({.map = map, .exit = exit});
      entering_ = map;
      return true;
    };
  }

  // Whether a map change waits for its map to be entered.
  [[nodiscard]] bool entering() const { return entering_.has_value(); }

  // One frame of the app, after the session's tick.
  void answer(dwe::session::StoryAdapter& story, dwe::session::StoryScenes& scenes,
              dwe::session::GameSession& session) {
    if (confirmTexts_ && (++frames_ % 2) == 0) {
      story.dialogue().press({.confirm = true}, false);
    }
    if (const auto entered = std::exchange(entering_, std::nullopt)) {
      story.mapEntered(*entered);
    }
    answerScenes(scenes);
    if (auto autosave = session.takeAutosaved()) {
      log_.autosaves.insert(log_.autosaves.end(), autosave->reasons.begin(),
                            autosave->reasons.end());
    }
  }

  [[nodiscard]] const AppLog& log() const { return log_; }
  void clearLog() { log_ = {}; }

private:
  void answerScenes(dwe::session::StoryScenes& scenes) {
    if (auto battle = scenes.takeBattleRequest()) {
      log_.battles.push_back(*battle);
      scenes.battleFinished(battleOutcome_);
    }
    if (auto screen = scenes.takeScreenRequest()) {
      log_.screens.push_back(screen->screen);
      if (screen->waits) {
        scenes.screenClosed();
      }
    }
    if (auto scene = scenes.takePartnerScene()) {
      log_.partnerScenes.push_back(scene->scene);
      scenes.partnerSceneFinished();
    }
    log_.gameEnded = log_.gameEnded || scenes.takeGameEnded();
  }

  BattleOutcome battleOutcome_ = BattleOutcome::Victory;
  bool confirmTexts_ = false;
  std::uint64_t frames_ = 0;
  std::optional<std::int32_t> entering_;
  AppLog log_;
};

} // namespace story_stages
