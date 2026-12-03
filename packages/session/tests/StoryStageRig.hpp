#pragma once

#include <dwe/assets/virtual_file_system.hpp>
#include <dwe/game/partner/species.hpp>
#include <dwe/game/save/storage.hpp>
#include <dwe/session/game_session.hpp>
#include <dwe/session/story_adapter.hpp>
#include <dwe/session/story_lock.hpp>
#include <dwe/session/story_scenes.hpp>

#include <doctest/doctest.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "StoryAppSide.hpp"
#include "session_fixture.hpp"

// A new game with the story and its scenes, played frame by frame with the app's side
// (StoryAppSide.hpp) answering what the story asks for.
namespace story_stages {

using dwe::game::story::SectionRef;

inline constexpr int DefaultFrames = 600;
// More than the ruleset's autosave window (rules/original/save.yaml: coalesce_seconds).
inline constexpr int AutosaveFrames = 200;

class StageRig {
public:
  // A new game on `files`, with these species (nullptr: the ruleset's), at the story lock's
  // `stage`.
  StageRig(const dwe::assets::VirtualFileSystem& files, std::string_view stage,
           std::shared_ptr<const dwe::game::partner::SpeciesTable> species) {
    auto adapter = std::make_unique<dwe::session::StoryAdapter>(
        dwe::session::StoryAdapterDesc{.files = &files});
    adapter->setStoryStage(std::string{stage});
    story_ = adapter.get();
    auto scenes =
        std::make_unique<dwe::session::StoryScenes>(dwe::session::StoryScenesDesc{.story = story_});
    scenes_ = scenes.get();
    std::vector<std::unique_ptr<dwe::session::SessionSystem>> systems;
    systems.push_back(std::move(adapter));
    systems.push_back(std::move(scenes));
    startGame(files, std::move(species), std::move(systems));
    story_->setMapChangeTarget(app_.mapChangeTarget());
    // The game's first frame: the scenes see the new game's residents before any event.
    runFor(1);
    app_.clearLog();
  }

  // Asks for a section and plays frames until no script runs (at most `frames`).
  void play(SectionRef section, int frames = DefaultFrames) {
    REQUIRE(story_->request(section, dwe::game::story::StartTiming::Now) ==
            dwe::game::story::RequestOutcome::Accepted);
    run(frames);
  }

  // Plays frames until no script runs and no map waits to be entered (at most `frames`).
  void run(int frames = DefaultFrames) {
    for (int frame = 0; frame < frames; ++frame) {
      tick();
      if (!story_->scriptRunning() && !app_.entering()) {
        return;
      }
    }
  }

  // Plays `frames` frames whatever runs: an autosave waits for its window to close.
  void runFor(int frames) {
    for (int frame = 0; frame < frames; ++frame) {
      tick();
    }
  }

  [[nodiscard]] StoryAppSide& app() { return app_; }
  [[nodiscard]] const AppLog& log() const { return app_.log(); }
  [[nodiscard]] dwe::session::StoryAdapter& story() { return *story_; }
  [[nodiscard]] dwe::session::StoryScenes& scenes() { return *scenes_; }

  [[nodiscard]] bool trigger(std::int32_t trigger) const {
    return story_->state().trigger(trigger).value_or(false);
  }
  [[nodiscard]] std::int64_t variable(std::int32_t variable) const {
    return story_->state().variable(variable).value_or(-1);
  }

  // The story lock of the ruleset this game plays, at another stage.
  [[nodiscard]] dwe::session::StoryLock lockAt(std::string_view stage) const {
    const dwe::ruleset::Section* section = session_->rules().current().section("story_lock");
    REQUIRE(section != nullptr);
    auto rules = dwe::session::readStoryLockRules(*section);
    REQUIRE(rules.has_value());
    return dwe::session::StoryLock{*rules, stage};
  }

private:
  void startGame(const dwe::assets::VirtualFileSystem& files,
                 std::shared_ptr<const dwe::game::partner::SpeciesTable> species,
                 std::vector<std::unique_ptr<dwe::session::SessionSystem>> systems) {
    auto session = dwe::session::GameSession::create(
        {.files = &files,
         .rulesetId = "original",
         .rules = std::nullopt,
         .species = std::move(species),
         .seed = 7,
         .storage = &storage_,
         .gameVersion = "test",
         .wallClock = [] { return dwe::session::testing::SaveDate; },
         .systems = std::move(systems)});
    REQUIRE_MESSAGE(session.has_value(), dwe::session::testing::errorOf(session));
    session_ = std::move(*session);
    auto started = session_->startNewGame();
    REQUIRE_MESSAGE(started.has_value(), dwe::session::testing::errorOf(started));
    REQUIRE(story_->runner() != nullptr);
  }

  void tick() {
    session_->tick(dwe::session::testing::Tick);
    app_.answer(*story_, *scenes_, *session_);
  }

  dwe::game::save::MemorySaveStorage storage_;
  std::unique_ptr<dwe::session::GameSession> session_;
  dwe::session::StoryAdapter* story_ = nullptr;
  dwe::session::StoryScenes* scenes_ = nullptr;
  StoryAppSide app_;
};

} // namespace story_stages
